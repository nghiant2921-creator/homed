#include <stdio.h>
#include <string.h>
#include <stdlib.h> // Thêm thu vi?n này d? s? d?ng realloc, malloc, free

typedef struct {
    int maSV;
    char ten[50];
    float diemTB;
} SinhVien;

void initSinhVien(SinhVien *sv, int maSV, const char *ten, float diemTB) {
    sv->maSV = maSV;
    strcpy(sv->ten, ten);
    sv->diemTB = diemTB;
}

void displaySinhVien(const SinhVien *sv) {
    printf("Ma SV: %d\n", sv->maSV);
    printf("Ten: %s\n", sv->ten);
    printf("Diem TB: %.2f\n", sv->diemTB);
}

void updateDiemTB(SinhVien *sv, float newDiemTB) {
    if (newDiemTB >= 0 && newDiemTB <= 10) {
        sv->diemTB = newDiemTB;
    } else {
        printf("Diem trung binh khong hop le!\n");
    }
}

int compareSinhVienByDiemTB(const SinhVien *sv1, const SinhVien *sv2) {
    if (sv1->diemTB > sv2->diemTB) return 1;
    if (sv1->diemTB < sv2->diemTB) return -1;
    return 0;
}

void copySinhVien(SinhVien *dest, const SinhVien *src) {
    dest->maSV = src->maSV;
    strcpy(dest->ten, src->ten);
    dest->diemTB = src->diemTB;
}

// max TB
SinhVien* findTopSinhVien(SinhVien *dsSV, int size) {
    if (size <= 0) return NULL;
    SinhVien *top = &dsSV[0];
    for (int i = 1; i < size; i++) {
        if (dsSV[i].diemTB > top->diemTB) {
            top = &dsSV[i];
        }
    }
    return top;
}

void sortSinhVienByDiemTB(SinhVien *dsSV, int size) {
    for (int i = 0; i < size - 1; i++) {
        for (int j = i + 1; j < size; j++) {
            if (dsSV[i].diemTB < dsSV[j].diemTB) {
                SinhVien temp;
                copySinhVien(&temp, &dsSV[i]);
                copySinhVien(&dsSV[i], &dsSV[j]);
                copySinhVien(&dsSV[j], &temp);
            }
        }
    }
}

SinhVien* addSinhVien(SinhVien *dsSV, int *size, int maSV, const char *ten, float diemTB) {
    SinhVien *temp = (SinhVien*) realloc(dsSV, (*size + 1) * sizeof(SinhVien));
    if (temp == NULL) {
        printf("Khong the cap phat them bo nho!\n");
        return dsSV;
    }
    dsSV = temp;
    initSinhVien(&dsSV[*size], maSV, ten, diemTB);
    (*size)++;
    return dsSV;
}

int main() {
    // Kh?i t?o sinh viên ban d?u
    SinhVien sv1, sv2;
    initSinhVien(&sv1, 1001, "Nguyen Van A", 8.5);
    initSinhVien(&sv2, 1002, "Le Thi B", 9.0);

    // Hi?n th? thông tin
    printf("Thong tin sinh vien 1:\n");
    displaySinhVien(&sv1);
    printf("\nThong tin sinh vien 2:\n");
    displaySinhVien(&sv2);

    // C?p nh?t di?m trung bình
    printf("\nCap nhat diem TB cho sv1:\n");
    updateDiemTB(&sv1, 9.5);
    displaySinhVien(&sv1);

    // So sánh hai sinh viên
    printf("\nSo sanh diem TB:\n");
    int result = compareSinhVienByDiemTB(&sv1, &sv2);
    if (result > 0) {
        printf("Sinh vien 1 co diem TB cao hon.\n");
    } else if (result < 0) {
        printf("Sinh vien 2 co diem TB cao hon.\n");
    } else {
        printf("Hai sinh vien co diem TB bang nhau.\n");
    }

    // Sao chép sinh viên
    SinhVien sv3;
    copySinhVien(&sv3, &sv1);
    printf("\nThong tin sinh vien 3 (sao chep tu sv1):\n");
    displaySinhVien(&sv3);

    // S? d?ng m?ng d?ng d? có th? dùng addSinhVien (realloc)
    int size = 0;
    SinhVien *dsSV = NULL;

    // Thêm sinh viên vào danh sách b?ng realloc
    dsSV = addSinhVien(dsSV, &size, 1003, "Tran Van C", 7.5);
    dsSV = addSinhVien(dsSV, &size, 1004, "Pham Thi D", 8.0);

    printf("\nDanh sach sinh vien cap phat dong:\n");
    for (int i = 0; i < size; i++) {
        printf("Sinh vien %d:\n", i + 1);
        displaySinhVien(&dsSV[i]);
    }

// 1. Kh?i t?o m?ng d?ng
//  int size = 0;
//    SinhVien *dsSV = NULL;

    // 2. Thêm nhi?u sinh viên hon vào danh sách
    dsSV = addSinhVien(dsSV, &size, 1001, "Nguyen Van A", 9.5);
    dsSV = addSinhVien(dsSV, &size, 1002, "Le Thi B", 9.0);
    dsSV = addSinhVien(dsSV, &size, 1003, "Tran Van C", 7.5);
    dsSV = addSinhVien(dsSV, &size, 1004, "Pham Thi D", 8.0);

    // 3. G?I HÀM S?P X?P T? CAO XU?NG TH?P
    sortSinhVienByDiemTB(dsSV, size);

    // 4. In ra danh sách dã s?p x?p
    printf("\n========================================\n");
    printf("DANH SACH SINH VIEN THEO DIEM TU CAO DEN THAP:\n");
    printf("========================================\n");
    for (int i = 0; i < size; i++) {
        printf("\nSinh vien %d:\n", i + 1);
        displaySinhVien(&dsSV[i]);
    }

    // 5. Gi?i phóng b? nh? d?ng
    free(dsSV);


    return 0;
}
