/* src/core/vm.c */
#include "vm.h"
#include "stack.h"
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void set_error(PalliativeVmError *err, PalliativeVmStatus code, size_t offset, const char *msg) {
    if (!err) return;
    err->code = code;
    err->byte_offset = offset;
    snprintf(err->message, sizeof(err->message), "%s", msg ? msg : "Unknown VM error");
}

PalliativeVmConfig palliative_vm_default_config(void) {
    PalliativeVmConfig cfg;
    cfg.max_stack = 256;
    cfg.max_instructions = 100000ULL;
    return cfg;
}

void palliative_vm_result_free(PalliativeVmResult *result) {
    if (!result) return;
    free(result->alerts);
    result->alerts = NULL;
    result->count = 0;
    result->capacity = 0;
}

static uint32_t read_u32_le(const uint8_t *p) {
    return ((uint32_t)p[0]) |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static int64_t read_i64_le(const uint8_t *p) {
    uint64_t u = ((uint64_t)p[0]) |
                 ((uint64_t)p[1] << 8) |
                 ((uint64_t)p[2] << 16) |
                 ((uint64_t)p[3] << 24) |
                 ((uint64_t)p[4] << 32) |
                 ((uint64_t)p[5] << 40) |
                 ((uint64_t)p[6] << 48) |
                 ((uint64_t)p[7] << 56);
    return (int64_t)u;
}

static bool operand_size_for(uint8_t op, size_t *out_size) {
    switch (op) {
        case OP_PUSH_I64:
            *out_size = PALLIATIVE_I64_OPERAND_SIZE;
            return true;
        case OP_LOAD_SENSOR:
            *out_size = PALLIATIVE_SENSOR_OPERAND_SIZE;
            return true;
        case OP_JMP:
        case OP_JZ:
            *out_size = PALLIATIVE_JUMP_OPERAND_SIZE;
            return true;
        case OP_POP:
        case OP_DUP:
        case OP_EMIT:
        case OP_ADD:
        case OP_SUB:
        case OP_MUL:
        case OP_DIV:
        case OP_MOD:
        case OP_EQ:
        case OP_LT:
        case OP_GT:
        case OP_HALT:
            *out_size = 0;
            return true;
        default:
            return false;
    }
}

/* Kiểm tra bytecode 2 lượt: chống lệnh sai định dạng và chống nhảy giữa thân toán hạng */
static PalliativeVmStatus validate_bytecode(const uint8_t *code, size_t len, PalliativeVmError *err) {
    if (!code || len == 0) {
        set_error(err, PALLIATIVE_VM_ERR_INVALID_ARG, 0, "Bytecode phac do khong duoc rong");
        return PALLIATIVE_VM_ERR_INVALID_ARG;
    }

    uint8_t *ins_map = (uint8_t *)calloc(len + 1, 1);
    if (!ins_map) {
        set_error(err, PALLIATIVE_VM_ERR_OUT_OF_MEMORY, 0, "Khong du bo nho cap phat ban do lenh");
        return PALLIATIVE_VM_ERR_OUT_OF_MEMORY;
    }

    /* Lượt 1: Xác định ranh giới từng lệnh */
    size_t offset = 0;
    while (offset < len) {
        ins_map[offset] = 1;
        uint8_t op = code[offset];
        size_t op_size = 0;
        if (!operand_size_for(op, &op_size)) {
            free(ins_map);
            set_error(err, PALLIATIVE_VM_ERR_BAD_OPCODE, offset, "Ma lenh opcode khong hop le");
            return PALLIATIVE_VM_ERR_BAD_OPCODE;
        }
        if (offset + 1 + op_size > len) {
            free(ins_map);
            set_error(err, PALLIATIVE_VM_ERR_TRUNCATED_INS, offset, "Lenh bytecode bi cat cut toan hang");
            return PALLIATIVE_VM_ERR_TRUNCATED_INS;
        }
        if (op == OP_LOAD_SENSOR && code[offset + 1] >= SENSOR_COUNT) {
            free(ins_map);
            set_error(err, PALLIATIVE_VM_ERR_INVALID_SENSOR, offset, "Chi so cam bien vuot pham vi (0..7)");
            return PALLIATIVE_VM_ERR_INVALID_SENSOR;
        }
        offset += 1 + op_size;
    }

    /* Lượt 2: Đảm bảo mọi lệnh JMP / JZ đều nhảy trúng đầu lệnh hợp lệ */
    offset = 0;
    while (offset < len) {
        uint8_t op = code[offset];
        size_t op_size = 0;
        operand_size_for(op, &op_size);
        if (op == OP_JMP || op == OP_JZ) {
            uint32_t target = read_u32_le(code + offset + 1);
            if ((size_t)target >= len || ins_map[target] == 0) {
                free(ins_map);
                set_error(err, PALLIATIVE_VM_ERR_BAD_JUMP, offset, "Dia chi nhay JMP/JZ khong hop le");
                return PALLIATIVE_VM_ERR_BAD_JUMP;
            }
        }
        offset += 1 + op_size;
    }

    free(ins_map);
    return PALLIATIVE_VM_OK;
}

static bool append_alert(PalliativeVmResult *res, int64_t alert_code) {
    if (res->count >= res->capacity) {
        size_t new_cap = (res->capacity == 0) ? 8 : res->capacity * 2;
        int64_t *new_buf = (int64_t *)realloc(res->alerts, new_cap * sizeof(int64_t));
        if (!new_buf) return false;
        res->alerts = new_buf;
        res->capacity = new_cap;
    }
    res->alerts[res->count++] = alert_code;
    return true;
}

static bool check_add_overflow(int64_t a, int64_t b, int64_t *out) {
    if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b)) return true;
    *out = a + b;
    return false;
}

static bool check_sub_overflow(int64_t a, int64_t b, int64_t *out) {
    if ((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b)) return true;
    *out = a - b;
    return false;
}

static bool check_mul_overflow(int64_t a, int64_t b, int64_t *out) {
    if (a > 0) {
        if (b > 0 && a > INT64_MAX / b) return true;
        if (b < 0 && b < INT64_MIN / a) return true;
    } else if (a < 0) {
        if (b > 0 && a < INT64_MIN / b) return true;
        if (b < 0 && b < INT64_MAX / a) return true;
    }
    *out = a * b;
    return false;
}

PalliativeVmStatus palliative_vm_execute(
    const uint8_t *bytecode,
    size_t bytecode_len,
    const int64_t sensors[SENSOR_COUNT],
    PalliativeVmConfig config,
    PalliativeVmResult *out_result,
    PalliativeVmError *out_error
) {
    if (!out_result || config.max_stack == 0 || config.max_instructions == 0) {
        set_error(out_error, PALLIATIVE_VM_ERR_INVALID_ARG, 0, "Tham so cau hinh VM khong hop le");
        return PALLIATIVE_VM_ERR_INVALID_ARG;
    }

    memset(out_result, 0, sizeof(PalliativeVmResult));
    if (out_error) memset(out_error, 0, sizeof(PalliativeVmError));

    PalliativeVmStatus val_status = validate_bytecode(bytecode, bytecode_len, out_error);
    if (val_status != PALLIATIVE_VM_OK) {
        return val_status;
    }

    int64_t default_sensors[SENSOR_COUNT] = {72, 72, 97, 97, 1, 15, 95, 0};
    const int64_t *active_sensors = sensors ? sensors : default_sensors;

    PalliativeStack stack;
    if (palliative_stack_init(&stack, config.max_stack) != PALLIATIVE_STACK_OK) {
        set_error(out_error, PALLIATIVE_VM_ERR_OUT_OF_MEMORY, 0, "Khong the khoi tao ngan xep VM");
        return PALLIATIVE_VM_ERR_OUT_OF_MEMORY;
    }

    size_t ip = 0;
    uint64_t steps = 0;
    PalliativeVmStatus status = PALLIATIVE_VM_OK;

    while (ip < bytecode_len) {
        if (steps >= config.max_instructions) {
            status = PALLIATIVE_VM_ERR_STEP_LIMIT;
            set_error(out_error, status, ip, "Vuot qua gioi han so buoc thuc thi (chong treo vong lap)");
            break;
        }
        steps++;

        size_t ins_offset = ip;
        uint8_t op = bytecode[ip++];

        if (op == OP_HALT) {
            break;
        } else if (op == OP_PUSH_I64) {
            int64_t v = read_i64_le(bytecode + ip);
            ip += PALLIATIVE_I64_OPERAND_SIZE;
            if (palliative_stack_push(&stack, palliative_val_from_i64(v)) != PALLIATIVE_STACK_OK) {
                status = PALLIATIVE_VM_ERR_STACK_OVERFLOW;
                set_error(out_error, status, ins_offset, "Tran ngan xep khi PUSH_I64");
                break;
            }
        } else if (op == OP_LOAD_SENSOR) {
            uint8_t sensor_idx = bytecode[ip++];
            int64_t v = active_sensors[sensor_idx];
            if (palliative_stack_push(&stack, palliative_val_from_i64(v)) != PALLIATIVE_STACK_OK) {
                status = PALLIATIVE_VM_ERR_STACK_OVERFLOW;
                set_error(out_error, status, ins_offset, "Tran ngan xep khi LOAD_SENSOR");
                break;
            }
        } else if (op == OP_POP) {
            PalliativeValue dummy;
            if (palliative_stack_pop(&stack, &dummy) != PALLIATIVE_STACK_OK) {
                status = PALLIATIVE_VM_ERR_STACK_UNDERFLOW;
                set_error(out_error, status, ins_offset, "Ngan xep rong khi POP");
                break;
            }
        } else if (op == OP_DUP) {
            PalliativeValue top;
            if (palliative_stack_peek(&stack, &top) != PALLIATIVE_STACK_OK) {
                status = PALLIATIVE_VM_ERR_STACK_UNDERFLOW;
                set_error(out_error, status, ins_offset, "Ngan xep rong khi DUP");
                break;
            }
            if (palliative_stack_push(&stack, top) != PALLIATIVE_STACK_OK) {
                status = PALLIATIVE_VM_ERR_STACK_OVERFLOW;
                set_error(out_error, status, ins_offset, "Tran ngan xep khi DUP");
                break;
            }
        } else if (op == OP_EMIT) {
            PalliativeValue val;
            if (palliative_stack_pop(&stack, &val) != PALLIATIVE_STACK_OK) {
                status = PALLIATIVE_VM_ERR_STACK_UNDERFLOW;
                set_error(out_error, status, ins_offset, "Ngan xep rong khi EMIT canh bao");
                break;
            }
            if (!append_alert(out_result, palliative_val_as_i64(val))) {
                status = PALLIATIVE_VM_ERR_OUT_OF_MEMORY;
                set_error(out_error, status, ins_offset, "Khong du bo nho ghi ma canh bao");
                break;
            }
        } else if (op == OP_JMP) {
            uint32_t target = read_u32_le(bytecode + ip);
            ip = (size_t)target;
        } else if (op == OP_JZ) {
            uint32_t target = read_u32_le(bytecode + ip);
            PalliativeValue cond;
            if (palliative_stack_pop(&stack, &cond) != PALLIATIVE_STACK_OK) {
                status = PALLIATIVE_VM_ERR_STACK_UNDERFLOW;
                set_error(out_error, status, ins_offset, "Ngan xep rong khi JZ");
                break;
            }
            if (palliative_val_as_i64(cond) == 0) {
                ip = (size_t)target;
            } else {
                ip += PALLIATIVE_JUMP_OPERAND_SIZE;
            }
        } else {
            /* Các phép toán 2 ngôi: pop toán hạng phải (rhs) trước, trái (lhs) sau */
            PalliativeValue rhs_val, lhs_val;
            if (palliative_stack_pop(&stack, &rhs_val) != PALLIATIVE_STACK_OK ||
                palliative_stack_pop(&stack, &lhs_val) != PALLIATIVE_STACK_OK) {
                status = PALLIATIVE_VM_ERR_STACK_UNDERFLOW;
                set_error(out_error, status, ins_offset, "Thieu toan hang tren ngan xep");
                break;
            }

            int64_t a = palliative_val_as_i64(lhs_val);
            int64_t b = palliative_val_as_i64(rhs_val);
            int64_t res = 0;

            if (op == OP_ADD) {
                if (check_add_overflow(a, b, &res)) {
                    status = PALLIATIVE_VM_ERR_ARITH_OVERFLOW;
                    set_error(out_error, status, ins_offset, "Tran so khi cong");
                    break;
                }
            } else if (op == OP_SUB) {
                if (check_sub_overflow(a, b, &res)) {
                    status = PALLIATIVE_VM_ERR_ARITH_OVERFLOW;
                    set_error(out_error, status, ins_offset, "Tran so khi tru");
                    break;
                }
            } else if (op == OP_MUL) {
                if (check_mul_overflow(a, b, &res)) {
                    status = PALLIATIVE_VM_ERR_ARITH_OVERFLOW;
                    set_error(out_error, status, ins_offset, "Tran so khi nhan");
                    break;
                }
            } else if (op == OP_DIV) {
                if (b == 0) {
                    status = PALLIATIVE_VM_ERR_DIV_ZERO;
                    set_error(out_error, status, ins_offset, "Loi chia cho 0 trong phac do");
                    break;
                }
                if (a == INT64_MIN && b == -1) {
                    status = PALLIATIVE_VM_ERR_ARITH_OVERFLOW;
                    set_error(out_error, status, ins_offset, "Tran so khi chia INT64_MIN / -1");
                    break;
                }
                res = a / b;
            } else if (op == OP_MOD) {
                if (b == 0) {
                    status = PALLIATIVE_VM_ERR_DIV_ZERO;
                    set_error(out_error, status, ins_offset, "Loi chia lay du cho 0");
                    break;
                }
                res = a % b;
            } else if (op == OP_EQ) {
                res = (a == b) ? 1 : 0;
            } else if (op == OP_LT) {
                res = (a < b) ? 1 : 0;
            } else if (op == OP_GT) {
                res = (a > b) ? 1 : 0;
            }

            if (palliative_stack_push(&stack, palliative_val_from_i64(res)) != PALLIATIVE_STACK_OK) {
                status = PALLIATIVE_VM_ERR_STACK_OVERFLOW;
                set_error(out_error, status, ins_offset, "Tran ngan xep khi day ket qua");
                break;
            }
        }
    }

    palliative_stack_destroy(&stack);
    if (status != PALLIATIVE_VM_OK) {
        palliative_vm_result_free(out_result);
    }
    return status;
}