# palliative_vm/engine.py
from __future__ import annotations
from dataclasses import dataclass
from typing import Iterable, Sequence
from . import _native
from .assembler import ALERTS, Instruction, assemble

ALERT_LABELS = {v: k for k, v in ALERTS.items()}


@dataclass(frozen=True)
class PatientSnapshot:
    hr: int
    hr_base: int
    spo2: int
    spo2_base: int
    pain_nrs: int
    torso_deg: int
    hip_pct: int
    still_sec: int

    def to_tuple(self) -> tuple[int, ...]:
        return (
            int(self.hr),
            int(self.hr_base),
            int(self.spo2),
            int(self.spo2_base),
            int(self.pain_nrs),
            int(self.torso_deg),
            int(self.hip_pct),
            int(self.still_sec),
        )


class PalliativeVM:
    """Máy ảo thực thi phác đồ chăm sóc giảm nhẹ cá nhân hóa."""

    def __init__(self, max_stack: int = 256, max_instructions: int = 100_000) -> None:
        if not isinstance(max_stack, int) or isinstance(max_stack, bool) or max_stack <= 0:
            raise ValueError("max_stack phai la so nguyen duong")
        if (
            not isinstance(max_instructions, int)
            or isinstance(max_instructions, bool)
            or max_instructions <= 0
        ):
            raise ValueError("max_instructions phai la so nguyen duong")
        self.max_stack = max_stack
        self.max_instructions = max_instructions

    def execute_bytecode(
        self, bytecode: bytes, sensors: Sequence[int] | PatientSnapshot | None = None
    ) -> list[int]:
        sensor_tuple = sensors.to_tuple() if isinstance(sensors, PatientSnapshot) else sensors
        return _native.execute(
            bytecode,
            sensors=sensor_tuple,
            max_stack=self.max_stack,
            max_instructions=self.max_instructions,
        )

    def run_protocol(
        self,
        protocol: Iterable[Instruction],
        sensors: Sequence[int] | PatientSnapshot | None = None,
    ) -> list[str]:
        bytecode = assemble(protocol)
        codes = self.execute_bytecode(bytecode, sensors=sensors)
        return [ALERT_LABELS.get(c, f"UNKNOWN_ALERT_{c}") for c in codes]