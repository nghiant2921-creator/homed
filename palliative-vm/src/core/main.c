/* src/core/main.c */
#include <stdio.h>
#include "vm.h"

int main(void) {
    /* Bytecode kiểm tra nhanh: nếu HR (sensor 0) < 45 -> EMIT ALERT_SEVERE_BRADYCARDIA (3) */
    const uint8_t code[] = {
        OP_LOAD_SENSOR, SENSOR_HR,
        OP_PUSH_I64, 45, 0, 0, 0, 0, 0, 0, 0,
        OP_LT,
        OP_JZ, 24, 0, 0, 0, /* Nếu không < 45, nhảy tới offset 24 (OP_HALT) */
        OP_PUSH_I64, ALERT_SEVERE_BRADYCARDIA, 0, 0, 0, 0, 0, 0, 0,
        OP_EMIT,
        OP_HALT
    };

    int64_t sensors[SENSOR_COUNT] = {39, 68, 95, 97, 2, 85, 20, 12};
    PalliativeVmResult res;
    PalliativeVmError err;

    PalliativeVmStatus st = palliative_vm_execute(
        code, sizeof(code), sensors, palliative_vm_default_config(), &res, &err
    );

    if (st != PALLIATIVE_VM_OK) {
        fprintf(stderr, "VM Error at %zu: %s\n", err.byte_offset, err.message);
        return 1;
    }

    printf("Palliative VM C Core san sang! So canh bao phat ra: %zu", res.count);
    if (res.count > 0) {
        printf(" (Ma canh bao = %lld)", (long long)res.alerts[0]);
    }
    printf("\n");

    palliative_vm_result_free(&res);
    return 0;
}