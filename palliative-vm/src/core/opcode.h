/* src/core/opcode.h */
#ifndef PALLIATIVE_VM_OPCODE_H
#define PALLIATIVE_VM_OPCODE_H

typedef enum {
    /* Thao tác ngăn xếp & Dữ liệu cảm biến */
    OP_PUSH_I64    = 0x01, /* +8 bytes (int64_t little-endian) */
    OP_POP         = 0x02, /* 0 bytes */
    OP_DUP         = 0x03, /* 0 bytes: nhân đôi đỉnh stack */
    OP_EMIT        = 0x04, /* 0 bytes: pop đỉnh stack và ghi vào danh sách cảnh báo */
    OP_LOAD_SENSOR = 0x05, /* +1 byte (chỉ số cảm biến 0..7) */

    /* Số học */
    OP_ADD         = 0x10,
    OP_SUB         = 0x11,
    OP_MUL         = 0x12,
    OP_DIV         = 0x13,
    OP_MOD         = 0x14,

    /* So sánh logic (đẩy 1 nếu đúng, 0 nếu sai) */
    OP_EQ          = 0x20,
    OP_LT          = 0x21,
    OP_GT          = 0x22,

    /* Điều khiển luồng */
    OP_JMP         = 0x30, /* +4 bytes (uint32_t byte offset đích) */
    OP_JZ          = 0x31, /* +4 bytes (pop điều kiện, nhảy nếu == 0) */
    OP_HALT        = 0xFF  /* 0 bytes: kết thúc thực thi */
} PalliativeOpCode;

/* Kích thước toán hạng cố định cho từng nhóm lệnh */
#define PALLIATIVE_I64_OPERAND_SIZE    8U
#define PALLIATIVE_SENSOR_OPERAND_SIZE 1U
#define PALLIATIVE_JUMP_OPERAND_SIZE   4U

/* Chỉ số 8 kênh sinh tồn & tư thế bệnh nhân truyền từ cảm biến biên */
typedef enum {
    SENSOR_HR         = 0, /* Nhịp tim hiện tại (BPM) */
    SENSOR_HR_BASE    = 1, /* Nhịp tim nghỉ nền cá nhân hóa (BPM) */
    SENSOR_SPO2       = 2, /* SpO2 hiện tại (%) */
    SENSOR_SPO2_BASE  = 3, /* SpO2 nền cá nhân hóa (%) */
    SENSOR_PAIN_NRS   = 4, /* Thang điểm đau NRS (0..10) */
    SENSOR_TORSO_DEG  = 5, /* Góc nghiêng thân trên từ camera (0..90 độ) */
    SENSOR_HIP_PCT    = 6, /* Tỷ lệ độ cao hông (0..100%) */
    SENSOR_STILL_SEC  = 7, /* Thời gian bất động (giây) */
    SENSOR_COUNT      = 8
} PalliativeSensorId;

/* Mã phân tầng cảnh báo lâm sàng xuất ra từ OP_EMIT */
typedef enum {
    ALERT_OK_STABLE            = 0,
    ALERT_BREAKTHROUGH_PAIN    = 1, /* Đau đột xuất / nhịp nhanh ban đêm */
    ALERT_HYPOXIA_DYSPNEA      = 2, /* Sụt giảm SpO2 so với nền hô hấp */
    ALERT_SEVERE_BRADYCARDIA   = 3, /* Nhịp tim chậm nguy kịch (< 45 BPM) */
    ALERT_FALL_COLLAPSE        = 4  /* Té ngã / trụy mạch -> kích hoạt VLM & cấp cứu */
} PalliativeAlertCode;

#endif /* PALLIATIVE_VM_OPCODE_H */