#ifndef MAT_MUL_H
#define MAT_MUL_H

typedef struct
{
    int rows;
    int cols;
    float *data;
} Mat;

/* dst(rows x cols) = a(rows x k) * b(k x cols) */
#define MAT_MUL(DST, A, B)                                                     \
    do                                                                         \
    {                                                                          \
        Mat *mat_mul_dst = (DST);                                              \
        const Mat *mat_mul_a = (A);                                            \
        const Mat *mat_mul_b = (B);                                            \
                                                                               \
        for (int mat_mul_r = 0; mat_mul_r < mat_mul_a->rows; ++mat_mul_r)     \
        {                                                                      \
            for (int mat_mul_c = 0; mat_mul_c < mat_mul_b->cols; ++mat_mul_c) \
            {                                                                  \
                float mat_mul_sum = 0.0f;                                      \
                for (int mat_mul_k = 0; mat_mul_k < mat_mul_a->cols;          \
                     ++mat_mul_k)                                              \
                {                                                              \
                    mat_mul_sum +=                                             \
                        mat_mul_a->data[mat_mul_r * mat_mul_a->cols +          \
                                        mat_mul_k] *                          \
                        mat_mul_b->data[mat_mul_k * mat_mul_b->cols +          \
                                        mat_mul_c];                            \
                }                                                              \
                mat_mul_dst->data[mat_mul_r * mat_mul_dst->cols + mat_mul_c] = \
                    mat_mul_sum;                                               \
            }                                                                  \
        }                                                                      \
    } while (0)

/* Ten viet thuong de duy tri cach dung ngan gon. */
#define mat_mul(DST, A, B) MAT_MUL(DST, A, B)

#endif
