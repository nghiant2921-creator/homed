#ifndef ALLOCA_H
#define ALLOCA_H

#include <stddef.h>

#if defined(_WIN32) || defined(_WIN64)
#include <malloc.h>
#define STACK_ALLOC(type, count) ((type *)_alloca((size_t)(count) * sizeof(type)))
#else
#include <alloca.h>
#define STACK_ALLOC(type, count) ((type *)alloca((size_t)(count) * sizeof(type)))
#endif

#endif