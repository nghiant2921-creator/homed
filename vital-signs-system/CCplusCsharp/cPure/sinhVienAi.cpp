#include <stdio.h>
#include <string.h>
#include <stdlib.h> // Thêm thu vi?n d? dùng realloc và free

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

// Hàm tìm sinh viên di?m cao nh?t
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

// Hàm s?p x?p sinh viên theo di?m trung bình tang d?n (th?p d?n cao)
void sortSinhVienAscending(SinhVien *dsSV, int size) {
    for (int i = 0; i < size - 1; i++) {
        for (int j = i + 1; j < size; j++) {
            if (dsSV[i].diemTB > dsSV[j].diemTB) { // So sánh > d? dua di?m th?p lên tru?c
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
        printf("Khong the cap phat b? nho!\n");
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

    // =========================================================
    // CODE CHÈN VÀO CU?I MAIN(): T?O DANH SÁCH & S?P X?P ÐI?M T? TH?P Ð?N CAO
    // =========================================================
    int size = 0;
    SinhVien *dsSV = NULL;

    // Thêm các sinh viên vào m?ng d?ng
    dsSV = addSinhVien(dsSV, &size, 1003, "Tran Van C", 7.5);
    dsSV = addSinhVien(dsSV, &size, 1004, "Pham Thi D", 8.0);
    dsSV = addSinhVien(dsSV, &size, 1005, "Hoang Van E", 6.2);
    dsSV = addSinhVien(dsSV, &size, 1006, "Vu Thi F", 9.1);

    // Ti?n hành s?p x?p danh sách theo di?m th?p d?n cao
    sortSinhVienAscending(dsSV, size);

    // In ra toàn b? danh sách dã s?p x?p
    printf("\n========================================\n");
    printf("DANH SACH SINH VIEN THEO DIEM THAP DEN CAO:\n");
    printf("========================================\n");
    for (int i = 0; i < size; i++) {
        printf("\nSinh vien %d:\n", i + 1);
        displaySinhVien(&dsSV[i]);
    }

    // Gi?i phóng b? nh? d?ng
    free(dsSV);

    return 0;
}
