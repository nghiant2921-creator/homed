#include <stdio.h>
#include <stdlib.h>int 

main() {
    int *arr;
    int n = 5;

    arr = (int*)malloc(n * sizeof(int));  // C?p phát b? nh? ban d?u
    if (arr == NULL) {
        printf("Không th? c?p phát b? nh?.\n");
        return 1;
    }

    for (int i = 0; i < n; i++) {
        arr[i] = i + 1;
    }

    // Thay d?i kích thu?c m?ng thành 8 ph?n t?
    n = 8;
    arr = (int*)realloc(arr, n * sizeof(int));
    if (arr == NULL) {
        printf("Không th? thay d?i kích thu?c b? nh?.\n");
        return 1;
    }

    for (int i = 5; i < n; i++) {
        arr[i] = i + 1;
    }

    for (int i = 0; i < n; i++) {
        printf("%d ", arr[i]);  // In ra m?ng sau khi thay d?i kích thu?c
    }

    free(arr);  // Gi?i phóng b? nh?
    return 0;
}

/*

1 2 3 4 5 6 7 8
--------------------------------
Process exited after 0.05734 seconds with return value 0
Press any key to continue . . .

*/
