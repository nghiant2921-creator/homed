#include <stdio.h>
#include <stdlib.h>
#include <math.h>

typedef struct
{
    int in_dim;
    int hidden_dim;
    int out_dim;
    float *w1; // [hidden_dim * in_dim]
    float *b1; // [hidden_dim]
    float *w2; // [out_dim * hidden_dim]
    float *b2; // [out_dim]
} CompactOncoNet;

int load_weights(const char *path, CompactOncoNet *net)
{
    FILE *fp = fopen(path, "rb");
    if (!fp)
    {
        perror("Khong mo duoc file trong so");
        return -1;
    }

    size_t n_w1 = (size_t)net->hidden_dim * net->in_dim;
    size_t n_b1 = (size_t)net->hidden_dim;
    size_t n_w2 = (size_t)net->out_dim * net->hidden_dim;
    size_t n_b2 = (size_t)net->out_dim;

    if (fread(net->w1, sizeof(float), n_w1, fp) != n_w1 ||
        fread(net->b1, sizeof(float), n_b1, fp) != n_b1 ||
        fread(net->w2, sizeof(float), n_w2, fp) != n_w2 ||
        fread(net->b2, sizeof(float), n_b2, fp) != n_b2)
    {
        fprintf(stderr, "Loi doc du lieu trong so (khong du kich thuoc)\n");
        fclose(fp);
        return -1;
    }
    fclose(fp);
    return 0;
}

static inline float relu(float x)
{
    return x > 0.0f ? x : 0.0f;
}

void predict_risk(const CompactOncoNet *net, const float *x, float *out_scores)
{
    float *h = (float *)malloc((size_t)net->hidden_dim * sizeof(float));

    for (int i = 0; i < net->hidden_dim; i++)
    {
        double acc = net->b1[i];
        const float *row = net->w1 + (size_t)i * net->in_dim;
        for (int j = 0; j < net->in_dim; j++)
        {
            acc += (double)row[j] * (double)x[j];
        }
        h[i] = relu((float)acc);
    }

    for (int o = 0; o < net->out_dim; o++)
    {
        double acc = net->b2[o];
        const float *row = net->w2 + (size_t)o * net->hidden_dim;
        for (int i = 0; i < net->hidden_dim; i++)
        {
            acc += (double)row[i] * (double)h[i];
        }
        out_scores[o] = (float)acc;
    }

    free(h);
}