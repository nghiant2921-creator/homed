# palliative_vm/assembler.py
from __future__ import annotations
import struct
from typing import Iterable, Tuple, Union

OPCODES = {
    "PUSH_I64": 0x01,
    "POP": 0x02,
    "DUP": 0x03,
    "EMIT": 0x04,
    "LOAD_SENSOR": 0x05,
    "ADD": 0x10,
    "SUB": 0x11,
    "MUL": 0x12,
    "DIV": 0x13,
    "MOD": 0x14,
    "EQ": 0x20,
    "LT": 0x21,
    "GT": 0x22,
    "JMP": 0x30,
    "JZ": 0x31,
    "HALT": 0xFF,
}

SENSORS = {
    "HR": 0,
    "HR_BASE": 1,
    "SPO2": 2,
    "SPO2_BASE": 3,
    "PAIN_NRS": 4,
    "TORSO_DEG": 5,
    "HIP_PCT": 6,
    "STILL_SEC": 7,
}

ALERTS = {
    "OK_STABLE": 0,
    "ALERT_BREAKTHROUGH_PAIN": 1,
    "ALERT_HYPOXIA_DYSPNEA": 2,
    "ALERT_SEVERE_BRADYCARDIA": 3,
    "ALERT_FALL_COLLAPSE": 4,
}

Instruction = Union[str, Tuple[str, ...]]


def _resolve_int(val: Union[int, str], table: dict[str, int], kind: str) -> int:
    if isinstance(val, int) and not isinstance(val, bool):
        return val
    if isinstance(val, str) and val.upper() in table:
        return table[val.upper()]
    raise ValueError(f"Gia tri {kind} khong hop le: {val!r}")


def assemble(instructions: Iterable[Instruction]) -> bytes:
    """Biên dịch danh sách lệnh phác đồ lâm sàng (2 lượt) thành bytecode."""
    labels: dict[str, int] = {}
    parsed: list[tuple[str, tuple]] = []
    offset = 0

    # Lượt 1: Thu thập nhãn nhảy (labels) và tính byte offset
    for item in instructions:
        if isinstance(item, str):
            if not item.endswith(":") or len(item) < 2:
                raise ValueError(f"Nhan phai ket thuc bang dau ':': {item!r}")
            label_name = item[:-1].strip()
            if label_name in labels:
                raise ValueError(f"Trung ten nhan: {label_name!r}")
            labels[label_name] = offset
            continue

        if not isinstance(item, tuple) or len(item) == 0:
            raise ValueError(f"Lenh phai la tuple hoac nhan chuoi: {item!r}")

        op = item[0].upper()
        if op not in OPCODES:
            raise ValueError(f"Ma lenh khong ho tro: {op!r}")

        parsed.append((op, item[1:]))
        if op == "PUSH_I64":
            offset += 9
        elif op == "LOAD_SENSOR":
            offset += 2
        elif op in ("JMP", "JZ"):
            offset += 5
        else:
            offset += 1

    # Lượt 2: Mã hóa nhị phân và giải địa chỉ nhãn nhảy
    out = bytearray()
    for op, args in parsed:
        out.append(OPCODES[op])
        if op == "PUSH_I64":
            if len(args) != 1:
                raise ValueError("PUSH_I64 can dung 1 toan hang")
            val = _resolve_int(args[0], ALERTS, "so nguyen / ma canh bao")
            out.extend(struct.pack("<q", val))
        elif op == "LOAD_SENSOR":
            if len(args) != 1:
                raise ValueError("LOAD_SENSOR can dung 1 ten/chi so cam bien")
            idx = _resolve_int(args[0], SENSORS, "cam bien")
            if not (0 <= idx < 8):
                raise ValueError(f"Chi so cam bien ngoai pham vi 0..7: {idx}")
            out.append(idx)
        elif op in ("JMP", "JZ"):
            if len(args) != 1:
                raise ValueError(f"{op} can dung 1 nhan dich hoac byte offset")
            target = args[0]
            if isinstance(target, str):
                if target not in labels:
                    raise ValueError(f"Khong tim thay nhan nhay: {target!r}")
                target_offset = labels[target]
            elif isinstance(target, int) and target >= 0:
                target_offset = target
            else:
                raise ValueError(f"Dich nhay khong hop le: {target!r}")
            out.extend(struct.pack("<I", target_offset))
        else:
            if len(args) != 0:
                raise ValueError(f"Lenh {op} khong nhan toan hang")

    return bytes(out)