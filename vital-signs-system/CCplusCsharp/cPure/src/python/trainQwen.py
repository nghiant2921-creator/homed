import json
import time
from pathlib import Path
import ollama

TEACHER_MODEL = "qwen2.5:32b"  # Đổi đúng tên tag model ~28GB trên máy anh
OUT_PATH = Path("./distill_onco_tcm_community.jsonl")

SYSTEM_PROMPT = """Bạn là trợ lý nghiên cứu y khoa tích hợp (Đông - Tây y, ung bướu, chăm sóc cộng đồng).
Chỉ trả lời trong phạm vi được hỏi, ngắn gọn, có cấu trúc:
1. Nhận định lâm sàng / triệu chứng trọng tâm
2. Lưu ý Tây y & chăm sóc cộng đồng (dấu hiệu cần chuyển tuyến/cảnh báo)
3. Góc nhìn / lưu ý phối hợp Đông y & an toàn tương tác
Không bịa đặt số liệu hoặc phác đồ ngoài phạm vi."""

# Danh sách chủ đề giới hạn cho ung bướu, chăm sóc cộng đồng & Đông-Tây y
SEEDS = [
    "Bệnh nhân ung thư phổi đang hóa trị bị mệt mỏi nhiều và chán ăn tại nhà: hướng theo dõi cộng đồng và lưu ý phối hợp kiện tỳ.",
    "Quản lý buồn nôn, nôn sau hóa trị ở tuyến cơ sở và những dấu hiệu mất nước cần can thiệp y tế ngay.",
    "Chăm sóc giảm nhẹ đau mức độ vừa ở bệnh nhân ung thư giai đoạn tiến triển tại nhà và theo dõi tác dụng phụ thuốc.",
    "Lưu ý tương tác và an toàn khi kết hợp vị thuốc bổ khí/hoạt huyết với thuốc điều trị ung thư đường uống.",
    "Hướng dẫn gia đình theo dõi giấc ngủ, lo âu và tình trạng phù nhẹ ở người bệnh chăm sóc tại cộng đồng.",
]


def distill_batch(seeds: list[str], out_file: Path) -> None:
    out_file.parent.mkdir(parents=True, exist_ok=True)
    with out_file.open("a", encoding="utf-8") as f:
        for idx, q in enumerate(seeds, start=1):
            t0 = time.time()
            res = ollama.chat(
                model=TEACHER_MODEL,
                messages=[
                    {"role": "system", "content": SYSTEM_PROMPT},
                    {"role": "user", "content": q},
                ],
                options={"temperature": 0.2},
            )
            record = {
                "id": idx,
                "domain": "oncology_tcm_community",
                "teacher_model": TEACHER_MODEL,
                "instruction": q,
                "response": res["message"]["content"],
                "latency_sec": round(time.time() - t0, 2),
            }
            f.write(json.dumps(record, ensure_ascii=False) + "\n")
            print(f"[{idx}/{len(seeds)}] Xong ({record['latency_sec']}s)")


if __name__ == "__main__":
    distill_batch(SEEDS, OUT_PATH)