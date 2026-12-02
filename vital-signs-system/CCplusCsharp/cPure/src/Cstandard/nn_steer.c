#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#define D_MODEL 640
#define N_LAYERS 12

typedef struct
{
    int d_model;
    float *w_fc1;     // [d_model * d_model]
    float *w_fc2;     // [d_model * d_model]
    float *steer_vec; // [d_model] - vector cấy từ Qwen (đã align về d_model)
    int steer_layer;  // Tầng muốn cấy vector
    float alpha;      // Hệ số khuếch đại (nên test nhỏ: 0.1 -> 1.5)
} SimpleNet;

// Nạp vector trọng số cấy ghép từ file nhị phân float32
int load_steering_vector(const char *path, float *out_vec, int dim)
{
    FILE *fp = fopen(path, "rb");
    if (!fp)
    {
        perror("Khong mo duoc file steering vector");
        return -1;
    }
    size_t read_n = fread(out_vec, sizeof(float), (size_t)dim, fp);
    fclose(fp);
    if (read_n != (size_t)dim)
    {
        fprintf(stderr, "Kich thuoc vector khong khop: doc duoc %zu / %d\n", read_n, dim);
        return -1;
    }
    return 0;
}

// Tính chuẩn L2 của vector để giám sát độ ổn định
float l2_norm(const float *x, int n)
{
    double sum = 0.0;
    for (int i = 0; i < n; i++)
    {
        sum += (double)x[i] * (double)x[i];
    }
    return (float)sqrt(sum);
}

// Phép biến đổi tuyến tính đơn giản: y = W * x (row-major [out_dim, in_dim])
void linear_forward(const float *W, const float *x, float *y, int out_dim, int in_dim)
{
    for (int r = 0; r < out_dim; r++)
    {
        double acc = 0.0;
        const float *row = W + (size_t)r * in_dim;
        for (int c = 0; c < in_dim; c++)
        {
            acc += (double)row[c] * (double)x[c];
        }
        y[r] = (float)acc;
    }
}

void gelu_inplace(float *x, int n)
{
    const float sqrt_2_over_pi = 0.7978845608f;
    for (int i = 0; i < n; i++)
    {
        float v = x[i];
        float cdf = 0.5f * (1.0f + tanhf(sqrt_2_over_pi * (v + 0.044715f * v * v * v)));
        x[i] = v * cdf;
    }
}

// Cấy vector vào luồng ẩn có giới hạn biên độ an toàn
void inject_steering(float *hidden, const float *steer_vec, int dim, float alpha, float max_norm_ratio)
{
    float h_norm = l2_norm(hidden, dim);
    float s_norm = l2_norm(steer_vec, dim);
    if (s_norm < 1e-8f)
        return;

    float effective_alpha = alpha;
    // Tránh đẩy vector lệch quá xa chuẩn của trạng thái ẩn hiện tại
    if (h_norm > 1e-6f && fabsf(effective_alpha) * s_norm > max_norm_ratio * h_norm)
    {
        effective_alpha = (alpha >= 0.0f ? 1.0f : -1.0f) * (max_norm_ratio * h_norm / s_norm);
    }

    for (int i = 0; i < dim; i++)
    {
        hidden[i] += effective_alpha * steer_vec[i];
    }
}

void forward_net(SimpleNet *net, const float *input, float *output)
{
    float *h = (float *)malloc((size_t)net->d_model * sizeof(float));
    float *tmp = (float *)malloc((size_t)net->d_model * sizeof(float));

    for (int i = 0; i < net->d_model; i++)
        h[i] = input[i];

    for (int layer = 0; layer < N_LAYERS; layer++)
    {
        linear_forward(net->w_fc1, h, tmp, net->d_model, net->d_model);
        gelu_inplace(tmp, net->d_model);
        linear_forward(net->w_fc2, tmp, h, net->d_model, net->d_model);

        if (layer == net->steer_layer && net->steer_vec != NULL)
        {
            inject_steering(h, net->steer_vec, net->d_model, net->alpha, 0.25f);
        }
    }

    for (int i = 0; i < net->d_model; i++)
        output[i] = h[i];

    free(h);
    free(tmp);
}

int main(void)
{
    SimpleNet net = {0};
    net.d_model = D_MODEL;
    net.steer_layer = N_LAYERS / 2;
    net.alpha = 1.0f;

    net.w_fc1 = (float *)calloc((size_t)D_MODEL * D_MODEL, sizeof(float));
    net.w_fc2 = (float *)calloc((size_t)D_MODEL * D_MODEL, sizeof(float));
    net.steer_vec = (float *)calloc(D_MODEL, sizeof(float));

    // Khởi tạo ma trận đơn vị mẫu để test luồng dữ liệu
    for (int i = 0; i < D_MODEL; i++)
    {
        net.w_fc1[(size_t)i * D_MODEL + i] = 1.0f;
        net.w_fc2[(size_t)i * D_MODEL + i] = 1.0f;
    }

    // Nếu đã có file steering_v_tgt.bin xuất từ Python, bật dòng dưới:
    // load_steering_vector("steering_v_tgt.bin", net.steer_vec, D_MODEL);

    float *x = (float *)calloc(D_MODEL, sizeof(float));
    float *y = (float *)calloc(D_MODEL, sizeof(float));
    for (int i = 0; i < D_MODEL; i++)
        x[i] = 0.01f;

    forward_net(&net, x, y);
    printf("Output L2 norm: %.6f\n", l2_norm(y, D_MODEL));

    free(net.w_fc1);
    free(net.w_fc2);
    free(net.steer_vec);
    free(x);
    free(y);
    return 0;
}