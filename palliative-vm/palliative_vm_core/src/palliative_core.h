#include "palliative_core.h"
#include <stdio.h>
#include <string.h>

// Ngưỡng phác đồ lâm sàng chăm sóc giảm nhẹ
#define RESP_RATE_CRITICAL_LOW   10   // Cảnh báo ngộ độc/quá liều Opioid
#define SPO2_CRITICAL_LOW        90
#define PAIN_FACE_THRESHOLD      6.0f // Ngưỡng đau trung bình-nặng cần VLM xác minh
#define AGITATION_THRESHOLD      0.75f
#define IMMOBILE_LIMIT_SEC       7200 // 2 giờ chưa xoay trở tư thế

void palliative_core_init(void) {
    // Khởi tạo trạng thái nội bộ hoặc bảng tra cứu tĩnh nếu cần
}

EvalResult palliative_evaluate_frame(const SensorFrame *frame) {
    EvalResult res;
    res.action = TRIAGE_NORMAL;
    res.reasons = REASON_NONE;
    memset(res.summary, 0, sizeof(res.summary));

    if (!frame || frame->magic != PALLIATIVE_MAGIC) {
        snprintf(res.summary, sizeof(res.summary), "INVALID_FRAME");
        return res;
    }

    // 1. Luật cấp cứu: Suy hô hấp do Opioid (Ưu tiên cao nhất - Red Flag)
    if ((frame->resp_rate > 0 && frame->resp_rate < RESP_RATE_CRITICAL_LOW) ||
        (frame->spo2 > 0 && frame->spo2 < SPO2_CRITICAL_LOW)) {
        res.action = TRIAGE_RED_FLAG;
        res.reasons |= REASON_OPIOID_RESP_DEPRESS;
    }

    // 2. Luật cấp cứu: Ngã hoặc gục tư thế đột ngột
    if (frame->posture_alert == 1) {
        res.action = TRIAGE_RED_FLAG;
        res.reasons |= REASON_FALL_OR_SLUMP;
    }

    // 3. Luật đánh thức VLM: Nghi ngờ đau nặng qua biểu cảm khuôn mặt
    if (frame->facial_pain_score >= PAIN_FACE_THRESHOLD) {
        if (res.action < TRIAGE_WAKE_VLM) {
            res.action = TRIAGE_WAKE_VLM;
        }
        res.reasons |= REASON_SEVERE_PAIN_FACE;
    }

    // 4. Luật đánh thức VLM: Mê sảng / kích động vận động cuối đời
    if (frame->agitation_index >= AGITATION_THRESHOLD) {
        if (res.action < TRIAGE_WAKE_VLM) {
            res.action = TRIAGE_WAKE_VLM;
        }
        res.reasons |= REASON_AGITATION_DELIRIUM;
    }

    // 5. Luật theo dõi chăm sóc điều dưỡng: Nguy cơ loét tì đè
    if (frame->immobile_seconds >= IMMOBILE_LIMIT_SEC) {
        if (res.action < TRIAGE_WATCH) {
            res.action = TRIAGE_WATCH;
        }
        res.reasons |= REASON_PROLONGED_IMMOBILITY;
    }

    // Đóng gói thông điệp tóm tắt
    snprintf(res.summary, sizeof(res.summary),
             "PID=%u | ACT=%d | RSN=0x%02X | RR=%u | PAIN=%.1f",
             frame->patient_hash_id, res.action, res.reasons,
             frame->resp_rate, frame->facial_pain_score);

    return res;
}