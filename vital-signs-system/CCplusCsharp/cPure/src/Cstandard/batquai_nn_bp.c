#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/* ============================================================================
 batquai_nn_bp.c (v3: Analytical Backprop + Mini-Batch + Heap + Binary I/O)

 Biên dịch & chạy trên Ubuntu 24.04:
 gcc -O3 -std=c99 -Wall -Wextra batquai_nn_bp.c -lm -o batquai_nn_bp
 ./batquai_nn_bp

 File này giữ nguyên chuẩn C99, đọc trực tiếp onco_tcm_xy.bin (nếu có) hoặc tự sinh bộ dữ liệu giả lập lớn hơn để test hiệu năng ngay, huấn luyện bằng mini-batch backpropagation, và lưu trọng số ra batquai_weights.bin
============================================================================ */

#define BQ_WEIGHTS_MAGIC 0x42514E4EU /* "BQNN" */
#define BQ_XY_MAGIC 0x42515859U      /* "BQXY" */
#define WEIGHTS_FILE "batquai_weights.bin"
#define XY_DATA_FILE "onco_tcm_xy.bin"

typedef struct
{
    size_t rows;
    size_t cols;
    float *data;
} Mat;

typedef struct
{
    uint32_t layer0;
    uint32_t layer1;
    uint32_t layer2;
    uint32_t bias;
    Mat w0; /* [(layer0 + bias) x layer1] */
    Mat w1; /* [(layer1 + bias) x layer2] */
} BQModel;

#define MAT_AT(m, r, c) (m).data[(r) * (m).cols + (c)]

/* ============================================================================
 1. HEAP MATRIX OPERATIONS
============================================================================ */
static Mat mat_alloc(size_t rows, size_t cols)
{
    assert(rows > 0 && cols > 0);
    float *buf = (float *)calloc(rows * cols, sizeof(float));
    if (!buf)
    {
        fprintf(stderr, "Lỗi cấp phát heap (%zu x %zu)\n", rows, cols);
        exit(EXIT_FAILURE);
    }
    return (Mat){.rows = rows, .cols = cols, .data = buf};
}

static void mat_free(Mat *m)
{
    if (m && m->data)
    {
        free(m->data);
        m->data = NULL;
        m->rows = 0;
        m->cols = 0;
    }
}

static void mat_zero(Mat m)
{
    for (size_t i = 0; i < m.rows * m.cols; ++i)
    {
        m.data[i] = 0.0f;
    }
}

static void mat_gen(Mat dst, float (*fn)(void))
{
    for (size_t i = 0; i < dst.rows * dst.cols; ++i)
    {
        dst.data[i] = fn();
    }
}

/* dst = a * b */
static void mat_mul(Mat dst, Mat a, Mat b)
{
    assert(a.cols == b.rows);
    assert(dst.rows == a.rows && dst.cols == b.cols);
    for (size_t r = 0; r < a.rows; ++r)
    {
        for (size_t c = 0; c < b.cols; ++c)
        {
            double sum = 0.0;
            for (size_t k = 0; k < a.cols; ++k)
            {
                sum += (double)MAT_AT(a, r, k) * (double)MAT_AT(b, k, c);
            }
            MAT_AT(dst, r, c) = (float)sum;
        }
    }
}

/* dst = a^T * b ; a: [M x K], b: [M x N], dst: [K x N] */
static void mat_mul_at_b(Mat dst, Mat a, Mat b)
{
    assert(a.rows == b.rows);
    assert(dst.rows == a.cols && dst.cols == b.cols);
    for (size_t r = 0; r < a.cols; ++r)
    {
        for (size_t c = 0; c < b.cols; ++c)
        {
            double sum = 0.0;
            for (size_t k = 0; k < a.rows; ++k)
            {
                sum += (double)MAT_AT(a, k, r) * (double)MAT_AT(b, k, c);
            }
            MAT_AT(dst, r, c) = (float)sum;
        }
    }
}

/* dst = a * b^T (chỉ dùng b_rows cột đầu của b) ; a: [M x K], b: [N x K], dst: [M x N] */
static void mat_mul_a_bt_cols(Mat dst, Mat a, Mat b, size_t k_cols)
{
    assert(k_cols <= a.cols && k_cols <= b.cols);
    assert(dst.rows == a.rows && dst.cols == b.rows);
    for (size_t r = 0; r < a.rows; ++r)
    {
        for (size_t c = 0; c < b.rows; ++c)
        {
            double sum = 0.0;
            for (size_t k = 0; k < k_cols; ++k)
            {
                sum += (double)MAT_AT(a, r, k) * (double)MAT_AT(b, c, k);
            }
            MAT_AT(dst, r, c) = (float)sum;
        }
    }
}

static float mse_loss(Mat pred, Mat target)
{
    assert(pred.rows == target.rows && pred.cols == target.cols);
    double total = 0.0;
    size_t n = pred.rows * pred.cols;
    for (size_t i = 0; i < n; ++i)
    {
        double d = (double)pred.data[i] - (double)target.data[i];
        total += d * d;
    }
    return (float)(total / (double)n);
}

/* ============================================================================
 2. ACTIVATION & RNG
============================================================================ */
static float sigmoidf_safe(float x)
{
    if (x >= 0.0f)
    {
        float z = expf(-x);
        return 1.0f / (1.0f + z);
    }
    else
    {
        float z = expf(x);
        return z / (1.0f + z);
    }
}

static float rng_norm(void)
{
    float u1 = ((float)rand() + 1.0f) / ((float)RAND_MAX + 2.0f);
    float u2 = ((float)rand() + 1.0f) / ((float)RAND_MAX + 2.0f);
    return sqrtf(-2.0f * logf(u1)) * cosf(6.2831853f * u2);
}

static void shuffle_indices(size_t *idx, size_t n)
{
    for (size_t i = n - 1; i > 0; --i)
    {
        size_t j = (size_t)rand() % (i + 1);
        size_t tmp = idx[i];
        idx[i] = idx[j];
        idx[j] = tmp;
    }
}

/* ============================================================================
 3. BINARY WEIGHT & DATASET I/O
============================================================================ */
static BQModel bq_model_alloc(uint32_t l0, uint32_t l1, uint32_t l2, uint32_t bias)
{
    BQModel m = {
        .layer0 = l0,
        .layer1 = l1,
        .layer2 = l2,
        .bias = bias,
        .w0 = mat_alloc((size_t)l0 + bias, (size_t)l1),
        .w1 = mat_alloc((size_t)l1 + bias, (size_t)l2),
    };
    return m;
}

static void bq_model_free(BQModel *m)
{
    if (!m)
        return;
    mat_free(&m->w0);
    mat_free(&m->w1);
}

static int bq_save_weights(const char *path, const BQModel *m)
{
    FILE *fp = fopen(path, "wb");
    if (!fp)
    {
        perror("Không mở được file để lưu trọng số");
        return -1;
    }
    uint32_t header[5] = {BQ_WEIGHTS_MAGIC, m->layer0, m->layer1, m->layer2, m->bias};
    if (fwrite(header, sizeof(uint32_t), 5, fp) != 5 ||
        fwrite(m->w0.data, sizeof(float), m->w0.rows * m->w0.cols, fp) != m->w0.rows * m->w0.cols ||
        fwrite(m->w1.data, sizeof(float), m->w1.rows * m->w1.cols, fp) != m->w1.rows * m->w1.cols)
    {
        fprintf(stderr, "Lỗi khi ghi file trọng số\n");
        fclose(fp);
        return -1;
    }
    fclose(fp);
    return 0;
}

static int bq_load_xy(const char *path, Mat *out_x, Mat *out_y)
{
    FILE *fp = fopen(path, "rb");
    if (!fp)
        return -1;

    uint32_t header[4];
    if (fread(header, sizeof(uint32_t), 4, fp) != 4 || header[0] != BQ_XY_MAGIC)
    {
        fprintf(stderr, "Header file dữ liệu (X, Y) không hợp lệ\n");
        fclose(fp);
        return -1;
    }

    size_t n_samples = (size_t)header[1];
    size_t in_dim = (size_t)header[2];
    size_t out_dim = (size_t)header[3];

    Mat x = mat_alloc(n_samples, in_dim);
    Mat y = mat_alloc(n_samples, out_dim);

    if (fread(x.data, sizeof(float), n_samples * in_dim, fp) != n_samples * in_dim ||
        fread(y.data, sizeof(float), n_samples * out_dim, fp) != n_samples * out_dim)
    {
        fprintf(stderr, "Dữ liệu (X, Y) bị thiếu\n");
        mat_free(&x);
        mat_free(&y);
        fclose(fp);
        return -1;
    }

    fclose(fp);
    *out_x = x;
    *out_y = y;
    return 0;
}

/* Tạo dữ liệu giả lập nếu chưa có onco_tcm_xy.bin để test nhanh */
static void generate_synthetic_xy(size_t n_samples, size_t in_dim, size_t out_dim, Mat *out_x, Mat *out_y)
{
    Mat x = mat_alloc(n_samples, in_dim);
    Mat y = mat_alloc(n_samples, out_dim);
    for (size_t i = 0; i < n_samples; ++i)
    {
        float sum = 0.0f;
        for (size_t j = 0; j < in_dim; ++j)
        {
            float v = 0.5f * (rng_norm() * 0.5f + 0.5f);
            if (v < 0.0f)
                v = 0.0f;
            if (v > 1.0f)
                v = 1.0f;
            MAT_AT(x, i, j) = v;
            sum += v;
        }
        size_t cls = (size_t)(sum * 10.0f) % out_dim;
        for (size_t c = 0; c < out_dim; ++c)
        {
            MAT_AT(y, i, c) = (c == cls) ? 0.85f : 0.05f;
        }
    }
    *out_x = x;
    *out_y = y;
}

/* ============================================================================
 4. MINI-BATCH FORWARD & ANALYTICAL BACKPROPAGATION
============================================================================ */
static void load_batch_a0(Mat a0, Mat x_full, const size_t *indices, size_t start, size_t b_len, uint32_t bias)
{
    for (size_t b = 0; b < b_len; ++b)
    {
        size_t row_idx = indices[start + b];
        for (size_t c = 0; c < x_full.cols; ++c)
        {
            MAT_AT(a0, b, c) = MAT_AT(x_full, row_idx, c);
        }
        if (bias > 0)
        {
            MAT_AT(a0, b, x_full.cols) = 1.0f;
        }
    }
}

static void extract_batch_y(Mat y_batch, Mat y_full, const size_t *indices, size_t start, size_t b_len)
{
    for (size_t b = 0; b < b_len; ++b)
    {
        size_t row_idx = indices[start + b];
        for (size_t c = 0; c < y_full.cols; ++c)
        {
            MAT_AT(y_batch, b, c) = MAT_AT(y_full, row_idx, c);
        }
    }
}

static void batch_forward(const BQModel *m, Mat a0, Mat z0, Mat a1, Mat z1, Mat a2, size_t b_len)
{
    /* Slice views theo b_len hàng đầu của các buffer */
    Mat a0_v = {.rows = b_len, .cols = a0.cols, .data = a0.data};
    Mat z0_v = {.rows = b_len, .cols = z0.cols, .data = z0.data};
    Mat a1_v = {.rows = b_len, .cols = a1.cols, .data = a1.data};
    Mat z1_v = {.rows = b_len, .cols = z1.cols, .data = z1.data};
    Mat a2_v = {.rows = b_len, .cols = a2.cols, .data = a2.data};

    mat_mul(z0_v, a0_v, m->w0);
    for (size_t r = 0; r < b_len; ++r)
    {
        for (size_t c = 0; c < m->layer1; ++c)
        {
            MAT_AT(a1_v, r, c) = sigmoidf_safe(MAT_AT(z0_v, r, c));
        }
        if (m->bias > 0)
        {
            MAT_AT(a1_v, r, m->layer1) = 1.0f;
        }
    }

    mat_mul(z1_v, a1_v, m->w1);
    for (size_t r = 0; r < b_len; ++r)
    {
        for (size_t c = 0; c < m->layer2; ++c)
        {
            MAT_AT(a2_v, r, c) = sigmoidf_safe(MAT_AT(z1_v, r, c));
        }
    }
}

static void batch_backward_step(
    BQModel *m,
    Mat a0, Mat a1, Mat a2, Mat y_batch,
    Mat delta2, Mat delta1, Mat grad_w1, Mat grad_w0,
    size_t b_len, float lr)
{
    Mat a0_v = {.rows = b_len, .cols = a0.cols, .data = a0.data};
    Mat a1_v = {.rows = b_len, .cols = a1.cols, .data = a1.data};
    Mat a2_v = {.rows = b_len, .cols = a2.cols, .data = a2.data};
    Mat y_v = {.rows = b_len, .cols = y_batch.cols, .data = y_batch.data};
    Mat delta2_v = {.rows = b_len, .cols = delta2.cols, .data = delta2.data};
    Mat delta1_v = {.rows = b_len, .cols = delta1.cols, .data = delta1.data};

    /* 1. delta2 = (2 / b_len) * (a2 - y) * a2 * (1 - a2) */
    float scale = 2.0f / (float)b_len;
    for (size_t r = 0; r < b_len; ++r)
    {
        for (size_t c = 0; c < m->layer2; ++c)
        {
            float a = MAT_AT(a2_v, r, c);
            float diff = a - MAT_AT(y_v, r, c);
            float dsig = a * (1.0f - a);
            MAT_AT(delta2_v, r, c) = scale * diff * dsig;
        }
    }

    /* 2. grad_w1 = a1^T * delta2 */
    mat_mul_at_b(grad_w1, a1_v, delta2_v);

    /* 3. delta1 = (delta2 * W1_non_bias^T) * h1 * (1 - h1) */
    mat_mul_a_bt_cols(delta1_v, delta2_v, m->w1, m->layer1);
    /* Lưu ý: m->w1 có kích thước [(layer1 + bias) x layer2].
       Để nhân delta2 [b_len x layer2] với W1^T [layer2 x layer1], ta lặp theo c và k đúng chiều */
    for (size_t r = 0; r < b_len; ++r)
    {
        for (size_t c = 0; c < m->layer1; ++c)
        {
            double acc = 0.0;
            for (size_t k = 0; k < m->layer2; ++k)
            {
                acc += (double)MAT_AT(delta2_v, r, k) * (double)MAT_AT(m->w1, c, k);
            }
            float h = MAT_AT(a1_v, r, c);
            MAT_AT(delta1_v, r, c) = (float)acc * h * (1.0f - h);
        }
    }

    /* 4. grad_w0 = a0^T * delta1 */
    mat_mul_at_b(grad_w0, a0_v, delta1_v);

    /* 5. Cập nhật trọng số SGD: W -= lr * grad_W */
    for (size_t i = 0; i < m->w1.rows * m->w1.cols; ++i)
    {
        m->w1.data[i] -= lr * grad_w1.data[i];
    }
    for (size_t i = 0; i < m->w0.rows * m->w0.cols; ++i)
    {
        m->w0.data[i] -= lr * grad_w0.data[i];
    }
}

static float evaluate_dataset_mse(const BQModel *m, Mat x_full, Mat y_full)
{
    size_t n = x_full.rows;
    Mat a0 = mat_alloc(n, (size_t)m->layer0 + m->bias);
    Mat z0 = mat_alloc(n, (size_t)m->layer1);
    Mat a1 = mat_alloc(n, (size_t)m->layer1 + m->bias);
    Mat z1 = mat_alloc(n, (size_t)m->layer2);
    Mat a2 = mat_alloc(n, (size_t)m->layer2);

    for (size_t r = 0; r < n; ++r)
    {
        for (size_t c = 0; c < x_full.cols; ++c)
        {
            MAT_AT(a0, r, c) = MAT_AT(x_full, r, c);
        }
        if (m->bias > 0)
        {
            MAT_AT(a0, r, x_full.cols) = 1.0f;
        }
    }

    batch_forward(m, a0, z0, a1, z1, a2, n);
    float loss = mse_loss(a2, y_full);

    mat_free(&a0);
    mat_free(&z0);
    mat_free(&a1);
    mat_free(&z1);
    mat_free(&a2);
    return loss;
}

int main(void)
{
    srand(42);

    Mat x_full = {0}, y_full = {0};
    if (bq_load_xy(XY_DATA_FILE, &x_full, &y_full) == 0)
    {
        printf("Đã nạp dữ liệu '%s': N=%zu, IN=%zu, OUT=%zu\n",
               XY_DATA_FILE, x_full.rows, x_full.cols, y_full.cols);
    }
    else
    {
        printf("Không thấy '%s' -> Sinh dữ liệu giả lập (N=1024, IN=8, OUT=4) để test.\n", XY_DATA_FILE);
        generate_synthetic_xy(1024, 8, 4, &x_full, &y_full);
    }

    uint32_t layer0 = (uint32_t)x_full.cols;
    uint32_t layer1 = 32;
    uint32_t layer2 = (uint32_t)y_full.cols;
    uint32_t bias = 1;

    BQModel model = bq_model_alloc(layer0, layer1, layer2, bias);
    mat_gen(model.w0, rng_norm);
    mat_gen(model.w1, rng_norm);

    size_t n_samples = x_full.rows;
    size_t batch_size = (n_samples >= 32) ? 32 : n_samples;
    size_t epochs = 200;
    float lr = 0.5f;

    size_t *indices = (size_t *)malloc(n_samples * sizeof(size_t));
    for (size_t i = 0; i < n_samples; ++i)
        indices[i] = i;

    Mat a0 = mat_alloc(batch_size, (size_t)layer0 + bias);
    Mat z0 = mat_alloc(batch_size, (size_t)layer1);
    Mat a1 = mat_alloc(batch_size, (size_t)layer1 + bias);
    Mat z1 = mat_alloc(batch_size, (size_t)layer2);
    Mat a2 = mat_alloc(batch_size, (size_t)layer2);
    Mat y_batch = mat_alloc(batch_size, (size_t)layer2);
    Mat delta2 = mat_alloc(batch_size, (size_t)layer2);
    Mat delta1 = mat_alloc(batch_size, (size_t)layer1);
    Mat grad_w1 = mat_alloc((size_t)layer1 + bias, (size_t)layer2);
    Mat grad_w0 = mat_alloc((size_t)layer0 + bias, (size_t)layer1);

    clock_t t_start = clock();

    for (size_t epoch = 1; epoch <= epochs; ++epoch)
    {
        shuffle_indices(indices, n_samples);

        for (size_t start = 0; start < n_samples; start += batch_size)
        {
            size_t b_len = start + batch_size <= n_samples ? batch_size : (n_samples - start);
            load_batch_a0(a0, x_full, indices, start, b_len, bias);
            extract_batch_y(y_batch, y_full, indices, start, b_len);
            mat_zero(grad_w1);
            mat_zero(grad_w0);

            batch_forward(&model, a0, z0, a1, z1, a2, b_len);
            batch_backward_step(&model, a0, a1, a2, y_batch, delta2, delta1, grad_w1, grad_w0, b_len, lr);
        }

        if (epoch % 20 == 0 || epoch == 1)
        {
            float loss = evaluate_dataset_mse(&model, x_full, y_full);
            printf("Epoch %3zu/%zu | MSE Loss: %.6f\n", epoch, epochs, loss);
        }
    }

    double elapsed_sec = (double)(clock() - t_start) / (double)CLOCKS_PER_SEC;
    printf("Hoàn tất huấn luyện %zu epochs trên %zu mẫu trong %.2fs.\n", epochs, n_samples, elapsed_sec);

    if (bq_save_weights(WEIGHTS_FILE, &model) == 0)
    {
        printf("Đã lưu trọng số vào '%s'.\n", WEIGHTS_FILE);
    }

    free(indices);
    mat_free(&a0);
    mat_free(&z0);
    mat_free(&a1);
    mat_free(&z1);
    mat_free(&a2);
    mat_free(&y_batch);
    mat_free(&delta2);
    mat_free(&delta1);
    mat_free(&grad_w1);
    mat_free(&grad_w0);
    bq_model_free(&model);
    mat_free(&x_full);
    mat_free(&y_full);

    return 0;
}