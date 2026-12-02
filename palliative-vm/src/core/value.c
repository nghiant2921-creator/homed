/* src/core/value.c */
#include "value.h"

PalliativeValue palliative_val_from_i64(int64_t v) {
    PalliativeValue out;
    out.i64 = v;
    return out;
}

int64_t palliative_val_as_i64(PalliativeValue v) {
    return v.i64;
}