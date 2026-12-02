# examples/home_palliative_triage.py
from palliative_vm import PalliativeVM, PatientSnapshot

# Phác đồ chăm sóc giảm nhẹ cá nhân hóa tại nhà:
# 1. Nhịp tim chậm < 45 BPM -> Cảnh báo ngộ độc opioid / suy tim
# 2. SpO2 tụt >= 4% so với ngưỡng nền cá nhân -> Cảnh báo khó thở / thiếu oxy
# 3. Đau NRS >= 7 VÀ nhịp tim vọt > 25 BPM so với nền -> Đau đột xuất
# 4. Góc thân >= 75 độ VÀ độ cao hông <= 20% VÀ bất động >= 15s -> Té ngã
HOME_PALLIATIVE_PROTOCOL = [
    # --- Nhánh 1: Nhịp tim chậm ---
    ("LOAD_SENSOR", "HR"),
    ("PUSH_I64", 45),
    ("LT",),
    ("JZ", "check_hypoxia"),
    ("PUSH_I64", "ALERT_SEVERE_BRADYCARDIA"),
    ("EMIT",),

    # --- Nhánh 2: Sụt SpO2 so với nền COPD/Ung thư phổi ---
    "check_hypoxia:",
    ("LOAD_SENSOR", "SPO2_BASE"),
    ("LOAD_SENSOR", "SPO2"),
    ("SUB",),
    ("PUSH_I64", 4),
    ("LT",),
    ("JZ", "emit_hypoxia"),
    ("JMP", "check_pain"),
    "emit_hypoxia:",
    ("PUSH_I64", "ALERT_HYPOXIA_DYSPNEA"),
    ("EMIT",),

    # --- Nhánh 3: Đau đột xuất kèm đáp ứng giao cảm ---
    "check_pain:",
    ("LOAD_SENSOR", "PAIN_NRS"),
    ("PUSH_I64", 7),
    ("LT",),
    ("JZ", "check_hr_surge"),
    ("JMP", "check_fall"),
    "check_hr_surge:",
    ("LOAD_SENSOR", "HR"),
    ("LOAD_SENSOR", "HR_BASE"),
    ("SUB",),
    ("PUSH_I64", 25),
    ("GT",),
    ("JZ", "check_fall"),
    ("PUSH_I64", "ALERT_BREAKTHROUGH_PAIN"),
    ("EMIT",),

    # --- Nhánh 4: Té ngã / Trụy mạch trên sàn ---
    "check_fall:",
    ("LOAD_SENSOR", "TORSO_DEG"),
    ("PUSH_I64", 75),
    ("LT",),
    ("JZ", "check_hip"),
    ("JMP", "end"),
    "check_hip:",
    ("LOAD_SENSOR", "HIP_PCT"),
    ("PUSH_I64", 20),
    ("GT",),
    ("JZ", "check_still"),
    ("JMP", "end"),
    "check_still:",
    ("LOAD_SENSOR", "STILL_SEC"),
    ("PUSH_I64", 15),
    ("LT",),
    ("JZ", "emit_fall"),
    ("JMP", "end"),
    "emit_fall:",
    ("PUSH_I64", "ALERT_FALL_COLLAPSE"),
    ("EMIT",),

    "end:",
    ("HALT",),
]

if __name__ == "__main__":
    vm = PalliativeVM()

    scenarios = {
        "BN1 - Nghi ngoi on dinh": PatientSnapshot(68, 70, 96, 97, 2, 82, 25, 120),
        "BN2 - Con dau dot xuat ban dem": PatientSnapshot(118, 78, 95, 96, 8, 45, 40, 2),
        "BN3 - Te nga trong nha ve sinh": PatientSnapshot(132, 75, 89, 96, 6, 86, 12, 22),
    }

    for name, snap in scenarios.items():
        alerts = vm.run_protocol(HOME_PALLIATIVE_PROTOCOL, sensors=snap)
        print(f"{name:32s} -> {alerts or ['OK_STABLE']}")