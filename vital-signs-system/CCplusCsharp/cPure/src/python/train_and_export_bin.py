import struct
from pathlib import Path
import numpy as np
import torch
import torch.nn as nn
from torch.utils.data import TensorDataset, DataLoader

# ==========================================
# 1. CẤU HÌNH KIẾN TRÚC & ĐƯỜNG DẪN
# ==========================================
MAGIC_NUMBER = 0x4F4E434F  # "ONCO" theo mã ASCII hex
IN_DIM = 64                # Số chiều đặc trưng đầu vào (triệu chứng, chỉ số, Đông-Tây y)
HIDDEN_DIM = 256           # Số nơ-ron lớp ẩn (có thể tăng lên 512/1024 tùy quy mô dữ liệu)
OUT_DIM = 4                # Ví dụ: 4 mức phân tầng nguy cơ / hướng can thiệp cộng đồng

EPOCHS = 40
BATCH_SIZE = 32
LR = 1e-3
EXPORT_PATH = Path("./onco_tcm_weights.bin")


# ==========================================
# 2. ĐỊNH NGHĨA MÔ HÌNH STUDENT (PYTORCH)
# ==========================================
class CompactOncoStudent(nn.Module):
    def __init__(self, in_dim: int, hidden_dim: int, out_dim: int):
        super().__init__()
        # Bố cục weight mặc định của PyTorch là [out_features, in_features] (Row-Major)
        self.fc1 = nn.Linear(in_dim, hidden_dim, bias=True)
        self.act = nn.ReLU()
        self.fc2 = nn.Linear(hidden_dim, out_dim, bias=True)

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        h = self.act(self.fc1(x))
        return self.fc2(h)


# ==========================================
# 3. TẠO / NẠP DỮ LIỆU CHƯNG CẤT TỪ QWEN
# ==========================================
def load_distilled_dataset(num_samples: int = 2000):
    """
    Thay thế hàm này bằng dữ liệu thật trích xuất từ file .jsonl của Qwen:
    - X: ma trận float32 [N, IN_DIM] (vector đặc trưng triệu chứng, xét nghiệm, tạng phủ)
    - Y_soft: phân phối xác suất (soft targets) hoặc nhãn từ Teacher Qwen [N, OUT_DIM]
    """
    rng = np.random.default_rng(42)
    X = rng.normal(0.0, 1.0, size=(num_samples, IN_DIM)).astype(np.float32)

    # Giả lập phân phối xác suất đầu ra (soft logits/probs) từ Qwen Teacher
    true_w = rng.normal(0.0, 0.5, size=(IN_DIM, OUT_DIM)).astype(np.float32)
    teacher_logits = X @ true_w
    teacher_probs = np.exp(teacher_logits) / np.sum(np.exp(teacher_logits), axis=1, keepdims=True)
    return X, teacher_probs.astype(np.float32)


# ==========================================
# 4. HÀM XUẤT TRỌNG SỐ SANG FILE NHỊ PHÂN (.BIN)
# ==========================================
def export_to_c_binary(model: CompactOncoStudent, out_path: Path) -> None:
    model.eval()
    with torch.no_grad():
        w1 = model.fc1.weight.detach().cpu().numpy().astype("<f4")  # [HIDDEN_DIM, IN_DIM]
        b1 = model.fc1.bias.detach().cpu().numpy().astype("<f4")    # [HIDDEN_DIM]
        w2 = model.fc2.weight.detach().cpu().numpy().astype("<f4")  # [OUT_DIM, HIDDEN_DIM]
        b2 = model.fc2.bias.detach().cpu().numpy().astype("<f4")    # [OUT_DIM]

    out_path.parent.mkdir(parents=True, exist_ok=True)
    with out_path.open("wb") as f:
        # Ghi 16 bytes header: magic, in_dim, hidden_dim, out_dim (int32 little-endian)
        header = struct.pack("<IIII", MAGIC_NUMBER, IN_DIM, HIDDEN_DIM, OUT_DIM)
        f.write(header)

        # Ghi tuần tự các mảng float32 liền kề nhau
        f.write(w1.tobytes(order="C"))
        f.write(b1.tobytes(order="C"))
        f.write(w2.tobytes(order="C"))
        f.write(b2.tobytes(order="C"))

    size_kb = out_path.stat().st_size / 1024.0
    print(f"✅ Đã xuất file trọng số nhị phân: {out_path} ({size_kb:.2f} KB)")
    print(f"   Kích thước: IN={IN_DIM}, HIDDEN={HIDDEN_DIM}, OUT={OUT_DIM}")


# ==========================================
# 5. VÒNG LẶP HUẤN LUYỆN (KNOWLEDGE DISTILLATION)
# ==========================================
def main():
    device = torch.device("cuda" if torch.cuda.is_available() else "cpu")
    print(f"🚀 Huấn luyện trên thiết bị: {device}")

    X_np, Y_probs_np = load_distilled_dataset()
    dataset = TensorDataset(torch.from_numpy(X_np), torch.from_numpy(Y_probs_np))
    loader = DataLoader(dataset, batch_size=BATCH_SIZE, shuffle=True)

    model = CompactOncoStudent(IN_DIM, HIDDEN_DIM, OUT_DIM).to(device)
    optimizer = torch.optim.AdamW(model.parameters(), lr=LR, weight_decay=1e-4)
    # KLDivLoss giúp Student khớp sát phân phối xác suất mềm của Qwen Teacher
    criterion = nn.KLDivLoss(reduction="batchmean")

    for epoch in range(1, EPOCHS + 1):
        model.train()
        total_loss = 0.0
        for batch_x, batch_target_probs in loader:
            batch_x = batch_x.to(device)
            batch_target_probs = batch_target_probs.to(device)

            optimizer.zero_grad()
            student_logits = model(batch_x)
            student_log_probs = torch.log_softmax(student_logits, dim=-1)
            loss = criterion(student_log_probs, batch_target_probs)
            loss.backward()
            optimizer.step()

            total_loss += loss.item() * batch_x.size(0)

        if epoch % 10 == 0 or epoch == 1:
            print(f"Epoch [{epoch:02d}/{EPOCHS}] - KL Loss: {total_loss / len(dataset):.6f}")

    # Kiểm thử 1 mẫu đầu vào toàn số 0.1 để đối chiếu với kết quả chạy bằng C
    model.eval()
    with torch.no_grad():
        test_x = torch.full((1, IN_DIM), 0.1, dtype=torch.float32, device=device)
        test_logits = model(test_x)
        test_probs = torch.softmax(test_logits, dim=-1).cpu().numpy()[0]
        print("🔍 Xác suất kiểm thử từ PyTorch:", np.round(test_probs, 6))

    export_to_c_binary(model, EXPORT_PATH)


if __name__ == "__main__":
    main()