#ifndef MAT_H
#define MAT_H

typedef struct
{
    int rows;
    int cols;
    float *data;
} Mat;

/*
 * Declares a stack buffer and a Mat wrapper in the current scope.
 * Example: STACK_MAT(hidden_layer, 1, 16);
 */
#define STACK_MAT(mat_var, r, c)                                      \
    float mat_var##_buf[(r) * (c)] = {0};                             \
    Mat mat_var = {                                                    \
        .rows = (r),                                                   \
        .cols = (c),                                                   \
        .data = mat_var##_buf                                          \
    }

#endif