/* tests/test_vm.c */
#include <assert.h>
#include <stdio.h>
#include "vm.h"

int main(void) {
    /* 1. Kiểm thử tính toán vượt ngưỡng nền: (HR - HR_BASE) > 30 -> EMIT 1 */
    const uint8_t prog[] = {
        OP_LOAD_SENSOR, SENSOR_HR,
        OP_LOAD_SENSOR, SENSOR_HR_BASE,
        OP_SUB,
        OP_PUSH_I64, 30, 0, 0, 0, 0, 0, 0, 0,
        OP_GT,
        OP_JZ, 25, 0, 0, 0,
        OP_PUSH_I64, ALERT_BREAKTHROUGH_PAIN, 0, 0, 0, 0, 0, 0, 0,
        OP_EMIT,
        OP_HALT
    };

    int64_t sensors[SENSOR_COUNT] = {125, 80, 96, 97, 7, 45, 50, 0};
    PalliativeVmResult res;
    PalliativeVmError err;
    PalliativeVmStatus st = palliative_vm_execute(
        prog, sizeof(prog), sensors, palliative_vm_default_config(), &res, &err
    );
    assert(st == PALLIATIVE_VM_OK);
    assert(res.count == 1 && res.alerts[0] == ALERT_BREAKTHROUGH_PAIN);
    palliative_vm_result_free(&res);

    /* 2. Kiểm thử chống treo vòng lặp vô hạn (max_instructions = 20) */
    const uint8_t inf_loop[] = {
        OP_JMP, 0, 0, 0, 0
    };
    PalliativeVmConfig tight_cfg = { .max_stack = 16, .max_instructions = 20 };
    st = palliative_vm_execute(inf_loop, sizeof(inf_loop), sensors, tight_cfg, &res, &err);
    assert(st == PALLIATIVE_VM_ERR_STEP_LIMIT);

    printf("Tat ca unit test loi C deu dat 100%%!\n");
    return 0;
}