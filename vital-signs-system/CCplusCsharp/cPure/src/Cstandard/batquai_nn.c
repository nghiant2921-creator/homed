#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* ============================================================================
 batquai_nn.c (v2: Heap Allocation + Binary Weight Save/Load)

 Biên dịch & chạy trên Ubuntu 24.04:
 gcc -O3 -std=c99 -Wall -Wextra batquai_nn.c -lm -o batquai_nn
 ./batquai_nn
============================================================================ */

#define BQ_MAGIC 0x42514E4EU /* "BQNN" */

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
 1. HEAP MATRIX MANAGEMENT
============================================================================ */
static Mat mat_alloc(size_t rows, size_t cols)
{
    assert(rows > 0 && cols > 0);
    float *buf = (float *)calloc(rows * cols, sizeof(float));
    if (!buf)
    {
        fprintf(stderr, "Lỗi cấp phát bộ nhớ heap (%zu x %zu)\n", rows, cols);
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

static void mat_set(Mat dst, float val)
{
    for (size_t i = 0; i < dst.rows * dst.cols; ++i)
    {
        dst.data[i] = val;
    }
}

static void mat_gen(Mat dst, float (*fn)(void))
{
    for (size_t i = 0; i < dst.rows * dst.cols; ++i)
    {
        dst.data[i] = fn();
    }
}

/* Copies src into top-left of dst, leaving extra bias columns untouched */
static void mat_cpy(Mat dst, Mat src)
{
    assert(dst.rows >= src.rows);
    assert(dst.cols >= src.cols);
    for (size_t r = 0; r < src.rows; ++r)
    {
        for (size_t c = 0; c < src.cols; ++c)
        {
            MAT_AT(dst, r, c) = MAT_AT(src, r, c);
        }
    }
}

/* Applies elementwise activation fn(x) from src into dst */
static void mat_fun(Mat dst, Mat src, float (*fn)(float))
{
    assert(dst.rows >= src.rows);
    assert(dst.cols >= src.cols);
    for (size_t r = 0; r < src.rows; ++r)
    {
        for (size_t c = 0; c < src.cols; ++c)
        {
            MAT_AT(dst, r, c) = fn(MAT_AT(src, r, c));
        }
    }
}

static void mat_mul(Mat dst, Mat a, Mat b)
{
    assert(a.cols == b.rows);
    assert(dst.rows == a.rows);
    assert(dst.cols == b.cols);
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

static float sq_diff(Mat a, Mat b)
{
    assert(a.rows == b.rows);
    assert(a.cols == b.cols);
    double total = 0.0;
    for (size_t i = 0; i < a.rows * a.cols; ++i)
    {
        double d = (double)a.data[i] - (double)b.data[i];
        total += d * d;
    }
    return (float)total;
}

static void mat_print(Mat m, const char *label)
{
    printf("%s (%zux%zu):\n", label, m.rows, m.cols);
    for (size_t r = 0; r < m.rows; ++r)
    {
        printf("  [");
        for (size_t c = 0; c < m.cols; ++c)
        {
            printf(" %6.3f", MAT_AT(m, r, c));
        }
        printf(" ]\n");
    }
}

/* ============================================================================
 2. BINARY WEIGHT SAVE / LOAD (CHECKPOINT)
 Header (20 bytes, uint32_t): [BQ_MAGIC, layer0, layer1, layer2, bias]
 Payload: w0.data (float32), then w1.data (float32)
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
        perror("Không mở được file để ghi trọng số");
        return -1;
    }

    uint32_t header[5] = {BQ_MAGIC, m->layer0, m->layer1, m->layer2, m->bias};
    if (fwrite(header, sizeof(uint32_t), 5, fp) != 5)
    {
        fprintf(stderr, "Lỗi ghi header trọng số\n");
        fclose(fp);
        return -1;
    }

    size_t n_w0 = m->w0.rows * m->w0.cols;
    size_t n_w1 = m->w1.rows * m->w1.cols;

    if (fwrite(m->w0.data, sizeof(float), n_w0, fp) != n_w0 ||
        fwrite(m->w1.data, sizeof(float), n_w1, fp) != n_w1)
    {
        fprintf(stderr, "Lỗi ghi dữ liệu trọng số ra file\n");
        fclose(fp);
        return -1;
    }

    fclose(fp);
    return 0;
}

static int bq_load_weights(const char *path, BQModel *out_m)
{
    FILE *fp = fopen(path, "rb");
    if (!fp)
    {
        perror("Không mở được file để đọc trọng số");
        return -1;
    }

    uint32_t header[5];
    if (fread(header, sizeof(uint32_t), 5, fp) != 5)
    {
        fprintf(stderr, "Lỗi đọc header trọng số\n");
        fclose(fp);
        return -1;
    }

    if (header[0] != BQ_MAGIC)
    {
        fprintf(stderr, "File trọng số không hợp lệ (Magic: 0x%08X)\n", header[0]);
        fclose(fp);
        return -1;
    }

    BQModel loaded = bq_model_alloc(header[1], header[2], header[3], header[4]);
    size_t n_w0 = loaded.w0.rows * loaded.w0.cols;
    size_t n_w1 = loaded.w1.rows * loaded.w1.cols;

    if (fread(loaded.w0.data, sizeof(float), n_w0, fp) != n_w0 ||
        fread(loaded.w1.data, sizeof(float), n_w1, fp) != n_w1)
    {
        fprintf(stderr, "File trọng số bị thiếu dữ liệu hoặc sai kích thước\n");
        bq_model_free(&loaded);
        fclose(fp);
        return -1;
    }

    fclose(fp);
    *out_m = loaded;
    return 0;
}

/* ============================================================================
 3. ACTIVATION, RNG & BAT QUAI LIFT
============================================================================ */
static float sigmoid(float x)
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

static void lift_2pow2_to_2pow3(Mat bat_quai_8x3, Mat tu_tuong_4x2)
{
    assert(tu_tuong_4x2.rows == 4 && tu_tuong_4x2.cols == 2);
    assert(bat_quai_8x3.rows == 8 && bat_quai_8x3.cols == 3);

    for (size_t upper_line = 0; upper_line < 2; ++upper_line)
    {
        for (size_t i = 0; i < 4; ++i)
        {
            size_t row = upper_line * 4 + i;
            MAT_AT(bat_quai_8x3, row, 0) = (float)upper_line;
            MAT_AT(bat_quai_8x3, row, 1) = MAT_AT(tu_tuong_4x2, i, 0);
            MAT_AT(bat_quai_8x3, row, 2) = MAT_AT(tu_tuong_4x2, i, 1);
        }
    }
}

static const char *TRIGRAM_NAMES[8] = {
    "000 Khon (Earth)",
    "001 Chan (Thunder)",
    "010 Kham (Water)",
    "011 Doai (Lake)",
    "100 Can  (Mountain)",
    "101 Ly   (Fire)",
    "110 Ton  (Wind)",
    "111 Can  (Heaven)"};

/* ============================================================================
 4. NETWORK FORWARD PASS
============================================================================ */
#define BATCH_LEN 8
#define LAYER_0 3
#define LAYER_1 4
#define LAYER_2 8
#define BIAS 1
#define WEIGHTS_FILE "batquai_weights.bin"

static void forward_pass(const BQModel *m, Mat a0, Mat z0, Mat a1, Mat z1, Mat a2)
{
    mat_mul(z0, a0, m->w0);
    mat_fun(a1, z0, sigmoid);
    if (m->bias > 0)
    {
        /* Đảm bảo cột bias cuối của a1 luôn là 1.0f sau mỗi forward pass */
        for (size_t r = 0; r < a1.rows; ++r)
        {
            MAT_AT(a1, r, a1.cols - 1) = 1.0f;
        }
    }
    mat_mul(z1, a1, m->w1);
    mat_fun(a2, z1, sigmoid);
}

static void print_predictions(Mat x, Mat a2)
{
    printf("\nDecoded Trigram Predictions:\n");
    for (size_t r = 0; r < x.rows; ++r)
    {
        size_t best_col = 0;
        for (size_t c = 1; c < a2.cols; ++c)
        {
            if (MAT_AT(a2, r, c) > MAT_AT(a2, r, best_col))
            {
                best_col = c;
            }
        }
        printf("  Input [%.0f %.0f %.0f] -> %-20s (conf: %.3f)\n",
               MAT_AT(x, r, 0), MAT_AT(x, r, 1), MAT_AT(x, r, 2),
               TRIGRAM_NAMES[best_col], MAT_AT(a2, r, best_col));
    }
}

int main(void)
{
    srand(42);

    float tu_tuong_raw[4 * 2] = {
        0.0f, 0.0f, /* Thai Am */
        0.0f, 1.0f, /* Thieu Duong */
        1.0f, 0.0f, /* Thieu Am */
        1.0f, 1.0f  /* Thai Duong */
    };
    Mat tu_tuong = {.rows = 4, .cols = 2, .data = tu_tuong_raw};

    Mat x = mat_alloc(BATCH_LEN, LAYER_0);
    lift_2pow2_to_2pow3(x, tu_tuong);

    Mat y = mat_alloc(BATCH_LEN, LAYER_2);
    for (size_t i = 0; i < BATCH_LEN; ++i)
    {
        MAT_AT(y, i, i) = 1.0f;
    }

    Mat a0 = mat_alloc(BATCH_LEN, LAYER_0 + BIAS);
    Mat z0 = mat_alloc(BATCH_LEN, LAYER_1);
    Mat a1 = mat_alloc(BATCH_LEN, LAYER_1 + BIAS);
    Mat z1 = mat_alloc(BATCH_LEN, LAYER_2);
    Mat a2 = mat_alloc(BATCH_LEN, LAYER_2);

    BQModel model = bq_model_alloc(LAYER_0, LAYER_1, LAYER_2, BIAS);
    Mat dw0 = mat_alloc(LAYER_0 + BIAS, LAYER_1);
    Mat dw1 = mat_alloc(LAYER_1 + BIAS, LAYER_2);

    /* Nạp lại trọng số nếu đã có file; nếu chưa có thì huấn luyện và lưu */
    BQModel loaded = {0};
    if (bq_load_weights(WEIGHTS_FILE, &loaded) == 0)
    {
        printf("Đã nạp trọng số từ '%s' (bỏ qua huấn luyện).\n", WEIGHTS_FILE);
        bq_model_free(&model);
        model = loaded;

        mat_set(a0, 1.0f);
        mat_set(a1, 1.0f);
        mat_cpy(a0, x);
        forward_pass(&model, a0, z0, a1, z1, a2);
        printf("Loss sau khi nạp file trọng số: %.6f\n", sq_diff(a2, y));
        print_predictions(x, a2);
    }
    else
    {
        printf("Chưa tìm thấy '%s' -> Bắt đầu huấn luyện...\n", WEIGHTS_FILE);
        mat_gen(model.w0, rng_norm);
        mat_gen(model.w1, rng_norm);

        mat_set(a0, 1.0f);
        mat_set(a1, 1.0f);
        mat_cpy(a0, x);

        const float eps = 1e-4f;
        const float alpha = 0.8f;
        const size_t epochs = 15000;
        const size_t prints = 10;

        for (size_t epoch = 0; epoch < epochs; ++epoch)
        {
            forward_pass(&model, a0, z0, a1, z1, a2);
            float base_loss = sq_diff(a2, y);

            if (epoch % (epochs / prints) == 0)
            {
                printf("  Epoch %5zu | Loss: %.6f\n", epoch, base_loss);
            }

            for (size_t i = 0; i < model.w0.rows * model.w0.cols; ++i)
            {
                float orig = model.w0.data[i];
                model.w0.data[i] = orig + eps;
                forward_pass(&model, a0, z0, a1, z1, a2);
                dw0.data[i] = (sq_diff(a2, y) - base_loss) / eps;
                model.w0.data[i] = orig;
            }

            for (size_t i = 0; i < model.w1.rows * model.w1.cols; ++i)
            {
                float orig = model.w1.data[i];
                model.w1.data[i] = orig + eps;
                forward_pass(&model, a0, z0, a1, z1, a2);
                dw1.data[i] = (sq_diff(a2, y) - base_loss) / eps;
                model.w1.data[i] = orig;
            }

            for (size_t i = 0; i < model.w0.rows * model.w0.cols; ++i)
            {
                model.w0.data[i] -= alpha * dw0.data[i];
            }
            for (size_t i = 0; i < model.w1.rows * model.w1.cols; ++i)
            {
                model.w1.data[i] -= alpha * dw1.data[i];
            }
        }

        forward_pass(&model, a0, z0, a1, z1, a2);
        printf("  Epoch %5zu | Loss: %.6f\n", epochs, sq_diff(a2, y));

        if (bq_save_weights(WEIGHTS_FILE, &model) == 0)
        {
            printf("Đã lưu trọng số thành công vào '%s'.\n", WEIGHTS_FILE);
        }

        print_predictions(x, a2);
    }

    /* Giải phóng toàn bộ bộ nhớ heap */
    mat_free(&x);
    mat_free(&y);
    mat_free(&a0);
    mat_free(&z0);
    mat_free(&a1);
    mat_free(&z1);
    mat_free(&a2);
    mat_free(&dw0);
    mat_free(&dw1);
    bq_model_free(&model);

    return 0;
}