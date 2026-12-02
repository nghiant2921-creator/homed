/* src/core/stack.c */
#include "stack.h"
#include <stdlib.h>

PalliativeStackStatus palliative_stack_init(PalliativeStack *stack, size_t capacity) {
    if (!stack || capacity == 0) {
        return PALLIATIVE_STACK_INVALID_ARG;
    }
    stack->items = (PalliativeValue *)calloc(capacity, sizeof(PalliativeValue));
    if (!stack->items) {
        return PALLIATIVE_STACK_INVALID_ARG;
    }
    stack->size = 0;
    stack->capacity = capacity;
    return PALLIATIVE_STACK_OK;
}

void palliative_stack_destroy(PalliativeStack *stack) {
    if (!stack) return;
    free(stack->items);
    stack->items = NULL;
    stack->size = 0;
    stack->capacity = 0;
}

PalliativeStackStatus palliative_stack_push(PalliativeStack *stack, PalliativeValue val) {
    if (!stack || !stack->items) return PALLIATIVE_STACK_INVALID_ARG;
    if (stack->size >= stack->capacity) return PALLIATIVE_STACK_OVERFLOW;
    stack->items[stack->size++] = val;
    return PALLIATIVE_STACK_OK;
}

PalliativeStackStatus palliative_stack_pop(PalliativeStack *stack, PalliativeValue *out) {
    if (!stack || !stack->items || !out) return PALLIATIVE_STACK_INVALID_ARG;
    if (stack->size == 0) return PALLIATIVE_STACK_UNDERFLOW;
    *out = stack->items[--stack->size];
    return PALLIATIVE_STACK_OK;
}

PalliativeStackStatus palliative_stack_peek(const PalliativeStack *stack, PalliativeValue *out) {
    if (!stack || !stack->items || !out) return PALLIATIVE_STACK_INVALID_ARG;
    if (stack->size == 0) return PALLIATIVE_STACK_UNDERFLOW;
    *out = stack->items[stack->size - 1];
    return PALLIATIVE_STACK_OK;
}