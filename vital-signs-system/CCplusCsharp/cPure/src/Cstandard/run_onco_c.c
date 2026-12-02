#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>

#define EXPECTED_MAGIC 0x4F4E434FU

/*
# 1. Huấn luyện trên GPU/CPU và xuất file onco_tcm_weights.bin
python3 train_and_export_bin.py

# 2. Biên dịch chương trình C với cờ tối ưu tốc độ (-O3)
gcc -O3 run_onco_c.c -lm -o run_onco_c

# 3. Chạy thử và đối chiếu mảng xác suất của C với mảng PyTorch in ra ở bước 1
./run_onco_c
*/

typedef struct
{
    uint32_t in_dim;
    uint32_t hidden_dim;
    uint32_t out_dim;
    float *w1; // [hidden_dim * in_dim]
    float *b1; // [hidden_dim]
    float *w2; // [out_dim * hidden_dim]
    float *b2; // [out_dim]
} CompactOncoNet;

int load_model_binary(const char *filepath, CompactOncoNet *net)
{
    FILE *fp = fopen(filepath, "rb");
    if (!fp)
    {
        perror("Loi mo file trong so");
        return -1;
    }

    uint32_t header[4];
    if (fread(header, sizeof(uint32_t), 4, fp) != 4)
    {
        fprintf(stderr, "Loi doc header\n");
        fclose(fp);
        return -1;
    }

    if (header[0] != EXPECTED_MAGIC)
    {
        fprintf(stderr, "Sai dinh dang file (Magic: 0x%X)\n", header[0]);
        fclose(fp);
        return -1;
    }

    net->in_dim = header[1];
    net->hidden_dim = header[2];
    net->out_dim = header[3];

    size_t n_w1 = (size_t)net->hidden_dim * net->in_dim;
    size_t n_b1 = (size_t)net->hidden_dim;
    size_t n_w2 = (size_t)net->out_dim * net->hidden_dim;
    size_t n_b2 = (size_t)net->out_dim;

    net->w1 = (float *)malloc(n_w1 * sizeof(float));
    net->b1 = (float *)malloc(n_b1 * sizeof(float));
    net->w2 = (float *)malloc(n_w2 * sizeof(float));
    net->b2 = (float *)malloc(n_b2 * sizeof(float));

    if (!net->w1 || !net->b1 || !net->w2 || !net->b2)
    {
        fprintf(stderr, "Khong du bo nho RAM\n");
        fclose(fp);
        return -1;
    }

    if (fread(net->w1, sizeof(float), n_w1, fp) != n_w1 ||
        fread(net->b1, sizeof(float), n_b1, fp) != n_b1 ||
        fread(net->w2, sizeof(float), n_w2, fp) != n_w2 ||
        fread(net->b2, sizeof(float), n_b2, fp) != n_b2)
    {
        fprintf(stderr, "File trong so bi cat cut hoac thieu du lieu\n");
        fclose(fp);
        return -1;
    }

    fclose(fp);
    return 0;
}

void free_model(CompactOncoNet *net)
{
    free(net->w1);
    free(net->b1);
    free(net->w2);
    free(net->b2);
}

void softmax(float *logits, uint32_t n)
{
    float max_val = logits[0];
    for (uint32_t i = 1; i < n; i++)
    {
        if (logits[i] > max_val)
            max_val = logits[i];
    }
    double sum = 0.0;
    for (uint32_t i = 0; i < n; i++)
    {
        logits[i] = expf(logits[i] - max_val);
        sum += logits[i];
    }
    for (uint32_t i = 0; i < n; i++)
    {
        logits[i] = (float)(logits[i] / sum);
    }
}

void infer_probs(const CompactOncoNet *net, const float *input, float *out_probs)
{
    float *h = (float *)malloc((size_t)net->hidden_dim * sizeof(float));

    // Tang 1: Linear + ReLU
    for (uint32_t i = 0; i < net->hidden_dim; i++)
    {
        double acc = net->b1[i];
        const float *row = net->w1 + (size_t)i * net->in_dim;
        for (uint32_t j = 0; j < net->in_dim; j++)
        {
            acc += (double)row[j] * (double)input[j];
        }
        h[i] = acc > 0.0 ? (float)acc : 0.0f;
    }

    // Tang 2: Linear + Softmax
    for (uint32_t o = 0; o < net->out_dim; o++)
    {
        double acc = net->b2[o];
        const float *row = net->w2 + (size_t)o * net->hidden_dim;
        for (uint32_t i = 0; i < net->hidden_dim; i++)
        {
            acc += (double)row[i] * (double)h[i];
        }
        out_probs[o] = (float)acc;
    }

    softmax(out_probs, net->out_dim);
    free(h);
}

int main(void)
{
    CompactOncoNet net = {0};
    if (load_model_binary("onco_tcm_weights.bin", &net) != 0)
    {
        return 1;
    }

    printf("Da nap mo hinh C thanh cong (IN=%u, HIDDEN=%u, OUT=%u)\n",
           net.in_dim, net.hidden_dim, net.out_dim);

    // Tao vector dau vao giong het mau test trong Python (toan 0.1)
    float *test_x = (float *)malloc((size_t)net.in_dim * sizeof(float));
    float *probs = (float *)malloc((size_t)net.out_dim * sizeof(float));
    for (uint32_t i = 0; i < net.in_dim; i++)
    {
        test_x[i] = 0.1f;
    }

    infer_probs(&net, test_x, probs);

    printf("Xac suat suy luan tu C: [");
    for (uint32_t i = 0; i < net.out_dim; i++)
    {
        printf("%.6f%s", probs[i], (i + 1 < net.out_dim) ? ", " : "");
    }
    printf("]\n");

    free(test_x);
    free(probs);
    free_model(&net);
    return 0;
}