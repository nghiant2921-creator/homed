#include <stdio.h>
#include <stdlib.h>int 

main() {
    int *arr;
    int n = 5;

    arr = (int*)malloc(n * sizeof(int));  // C?p phát b? nh? cho m?ng 5 ph?n t?
    if (arr == NULL) {
        printf("Không th? c?p phát b? nh?.\n");
        return 1;
    }

    for (int i = 0; i < n; i++) {
        arr[i] = i + 1;  // Gán giá tr?
    }

    for (int i = 0; i < n; i++) {
        printf("%d ", arr[i]);  // In ra giá tr? m?ng
    }

    free(arr);  // Gi?i phóng b? nh?
    return 0;
}

/*

1 2 3 4 5
--------------------------------
Process exited after 0.07617 seconds with return value 0
Press any key to continue . . .

*/
