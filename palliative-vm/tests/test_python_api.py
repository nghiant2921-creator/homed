# tests/test_python_api.py
import pytest
from palliative_vm import PalliativeVM, PatientSnapshot, assemble


def test_step_limit_protection():
    vm = PalliativeVM(max_instructions=50)
    infinite_code = assemble(["loop:", ("JMP", "loop")])
    with pytest.raises(RuntimeError, match="gioi han so buoc"):
        vm.execute_bytecode(infinite_code)


def test_palliative_protocol_execution():
    vm = PalliativeVM()
    protocol = [
        ("LOAD_SENSOR", "HR"),
        ("PUSH_I64", 45),
        ("LT",),
        ("JZ", "check_pain"),
        ("PUSH_I64", "ALERT_SEVERE_BRADYCARDIA"),
        ("EMIT",),
        "check_pain:",
        ("LOAD_SENSOR", "PAIN_NRS"),
        ("PUSH_I64", 7),
        ("LT",),
        ("JZ", "pain_alert"),
        ("JMP", "done"),
        "pain_alert:",
        ("PUSH_I64", "ALERT_BREAKTHROUGH_PAIN"),
        ("EMIT",),
        "done:",
        ("HALT",),
    ]
    patient = PatientSnapshot(
        hr=41, hr_base=65, spo2=94, spo2_base=96, pain_nrs=8, torso_deg=80, hip_pct=25, still_sec=10
    )
    alerts = vm.run_protocol(protocol, sensors=patient)
    assert alerts == ["ALERT_SEVERE_BRADYCARDIA", "ALERT_BREAKTHROUGH_PAIN"]