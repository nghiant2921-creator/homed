/* src/core/vm.h */
#ifndef PALLIATIVE_VM_VM_H
#define PALLIATIVE_VM_VM_H

#include <stddef.h>
#include <stdint.h>
#include "opcode.h"

typedef enum {
    PALLIATIVE_VM_OK = 0,
    PALLIATIVE_VM_ERR_INVALID_ARG,
    PALLIATIVE_VM_ERR_OUT_OF_MEMORY,
    PALLIATIVE_VM_ERR_BAD_OPCODE,
    PALLIATIVE_VM_ERR_TRUNCATED_INS,
    PALLIATIVE_VM_ERR_BAD_JUMP,
    PALLIATIVE_VM_ERR_INVALID_SENSOR,
    PALLIATIVE_VM_ERR_STACK_UNDERFLOW,
    PALLIATIVE_VM_ERR_STACK_OVERFLOW,
    PALLIATIVE_VM_ERR_DIV_ZERO,
    PALLIATIVE_VM_ERR_ARITH_OVERFLOW,
    PALLIATIVE_VM_ERR_STEP_LIMIT
} PalliativeVmStatus;

typedef struct {
    PalliativeVmStatus code;
    size_t byte_offset;
    char message[128];
} PalliativeVmError;

typedef struct {
    int64_t *alerts;
    size_t count;
    size_t capacity;
} PalliativeVmResult;

typedef struct {
    size_t max_stack;
    uint64_t max_instructions;
} PalliativeVmConfig;

PalliativeVmConfig palliative_vm_default_config(void);

PalliativeVmStatus palliative_vm_execute(
    const uint8_t *bytecode,
    size_t bytecode_len,
    const int64_t sensors[SENSOR_COUNT],
    PalliativeVmConfig config,
    PalliativeVmResult *out_result,
    PalliativeVmError *out_error
);

void palliative_vm_result_free(PalliativeVmResult *result);

#endif /* PALLIATIVE_VM_VM_H */