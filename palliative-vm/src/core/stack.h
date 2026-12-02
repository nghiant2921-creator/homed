/* src/core/stack.h */
#ifndef PALLIATIVE_VM_STACK_H
#define PALLIATIVE_VM_STACK_H

#include <stddef.h>
#include "value.h"

typedef enum {
    PALLIATIVE_STACK_OK = 0,
    PALLIATIVE_STACK_UNDERFLOW,
    PALLIATIVE_STACK_OVERFLOW,
    PALLIATIVE_STACK_INVALID_ARG
} PalliativeStackStatus;

typedef struct {
    PalliativeValue *items;
    size_t size;
    size_t capacity;
} PalliativeStack;

PalliativeStackStatus palliative_stack_init(PalliativeStack *stack, size_t capacity);
void palliative_stack_destroy(PalliativeStack *stack);
PalliativeStackStatus palliative_stack_push(PalliativeStack *stack, PalliativeValue val);
PalliativeStackStatus palliative_stack_pop(PalliativeStack *stack, PalliativeValue *out);
PalliativeStackStatus palliative_stack_peek(const PalliativeStack *stack, PalliativeValue *out);

#endif /* PALLIATIVE_VM_STACK_H */