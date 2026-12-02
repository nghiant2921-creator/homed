#ifndef PALLIATIVE_CORE_H
#define PALLIATIVE_CORE_H

#include <stdint.h>
#include <stdbool.h>

#define PALLIATIVE_SOCK_PATH "/tmp/palliative_sensor.sock"
#define PALLIATIVE_MAGIC     0x50414C4C // "PALL"

// Cờ phân loại mức độ ưu tiên & quyết định đánh thức VLM
typedef enum {
    TRIAGE_NORMAL       = 0, // Ổn định: Chỉ ghi log cục bộ, ngủ đông VLM
    TRIAGE_WATCH        = 1, // Theo dõi: Tăng tần suất lấy mẫu cảm biến
    TRIAGE_WAKE_VLM     = 2, // Bất thường: Đánh thức VLM phân tích hình ảnh/lưỡi/biểu cảm
    TRIAGE_RED_FLAG     = 3  // Cấp cứu giảm nhẹ: Kích hoạt báo động ngay lập tức
} TriageAction;

// Lý do kích hoạt (Bitmask để gộp nhiều cảnh báo cùng lúc)
typedef enum {
    REASON_NONE                 = 0,
    REASON_OPIOID_RESP_DEPRESS  = (1 << 0), // Nhịp thở < 10 lần/phút hoặc SpO2 tụt
    REASON_SEVERE_PAIN_FACE     = (1 << 1), // Điểm nhăn mặt (PAINAD/MediaPipe) cao
    REASON_PROLONGED_IMMOBILITY = (1 << 2), // Bất động > 120 phút (nguy cơ loét tì đè)
    REASON_AGITATION_DELIRIUM   = (1 << 3), // Cử động giật/kích động (YOLOv11-Pose)
    REASON_FALL_OR_SLUMP        = (1 << 4)  // Gục đầu/ngã khỏi giường
} TriggerReason;

// Gói tin cảm biến từ tầng thu thập (YOLOv11 + MediaPipe + Sinh tồn)
typedef struct __attribute__((packed)) {
    uint32_t magic;              // Kiểm tra tính toàn vẹn gói tin (PALLIATIVE_MAGIC)
    uint32_t patient_hash_id;    // ID đã khử định danh (PID)
    uint64_t timestamp_ms;       // Unix timestamp (ms)
    
    // Chỉ số sinh tồn
    uint8_t  resp_rate;          // Nhịp thở (lần/phút), 0 = không có dữ liệu
    uint8_t  spo2;               // % SpO2, 0 = không có dữ liệu
    uint16_t heart_rate;         // Nhịp tim (lần/phút)
    
    // Chỉ số thị giác máy tính tiền xử lý (nhẹ, chưa dùng VLM)
    float    facial_pain_score;  // 0.0 -> 10.0 (từ MediaPipe Face Mesh blendshapes)
    float    agitation_index;    // 0.0 -> 1.0 (biên độ dao động khớp từ YOLOv11-Pose)
    uint32_t immobile_seconds;   // Thời gian giữ nguyên tư thế (giây)
    uint8_t  posture_alert;      // 1 nếu góc thân người bất thường / ngã
} SensorFrame;

// Kết quả đánh giá từ thư viện tĩnh
typedef struct {
    TriageAction action;
    uint32_t     reasons;        // Tổ hợp bitmask của TriggerReason
    char         summary[128];   // Chuỗi tóm tắt ngắn gọn cho log/VLM prompt
} EvalResult;

// API của libpalliative_vm_core.a
void palliative_core_init(void);
EvalResult palliative_evaluate_frame(const SensorFrame *frame);

#endif // PALLIATIVE_CORE_H