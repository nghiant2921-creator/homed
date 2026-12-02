/* src/core/value.h */
#ifndef PALLIATIVE_VM_VALUE_H
#define PALLIATIVE_VM_VALUE_H

#include <stdint.h>

typedef struct {
    int64_t i64;
} PalliativeValue;

PalliativeValue palliative_val_from_i64(int64_t v);
int64_t palliative_val_as_i64(PalliativeValue v);

#endif /* PALLIATIVE_VM_VALUE_H */