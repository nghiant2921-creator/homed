#include <stdio.h>
#include "alloca.h"

static void process_signal(int length)
{
    float *signal_buf = STACK_ALLOC(float, length);

    for (int i = 0; i < length; ++i)
    {
        signal_buf[i] = (float)i * 0.5f;
    }

    printf("Signal (%d phan tu):", length);
    for (int i = 0; i < length; ++i)
    {
        printf(" %.1f", signal_buf[i]);
    }
    printf("\n");
}

int main(void)
{
    process_signal(8);
    return 0;
}
