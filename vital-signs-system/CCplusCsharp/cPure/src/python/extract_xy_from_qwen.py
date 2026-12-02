import argparse
import hashlib
import json
import math
import struct
from pathlib import Path


BQ_XY_MAGIC = 0x42515859  # "BQXY"
IN_DIM = 64
OUT_DIM = 4


def text_features(text: str, in_dim: int) -> list[float]:
    features = [0.0] * in_dim
    tokens = text.lower().replace("\n", " ").split()

    for token in tokens:
        digest = hashlib.blake2b(token.encode("utf-8"), digest_size=8).digest()
        index = int.from_bytes(digest[:4], "little") % in_dim
        sign = 1.0 if digest[4] & 1 else -1.0
        features[index] += sign * (1.0 / math.sqrt(len(tokens)))

    norm = math.sqrt(sum(value * value for value in features))
    if norm > 0:
        features = [value / norm for value in features]
    return features


def response_targets(response: str, out_dim: int) -> list[float]:
    digest = hashlib.blake2b(response.encode("utf-8"), digest_size=16).digest()
    values = [float(digest[index]) + 1.0 for index in range(out_dim)]
    total = sum(values)
    return [value / total for value in values]


def extract_xy(input_path: Path, output_path: Path, in_dim: int, out_dim: int) -> int:
    if not input_path.is_file():
        raise FileNotFoundError(f"Không tìm thấy file đầu vào: {input_path}")

    x_rows: list[list[float]] = []
    y_rows: list[list[float]] = []

    with input_path.open("r", encoding="utf-8-sig") as source:
        for line_number, line in enumerate(source, start=1):
            if not line.strip():
                continue
            try:
                record = json.loads(line)
            except json.JSONDecodeError as exc:
                raise ValueError(
                    f"JSON không hợp lệ tại dòng {line_number}: {exc.msg}"
                ) from exc

            instruction = str(record.get("instruction", ""))
            response = str(record.get("response", ""))
            if not instruction or not response:
                continue

            x_rows.append(text_features(f"{instruction} {response}", in_dim))
            y_rows.append(response_targets(response, out_dim))

    if not x_rows:
        raise ValueError("Không có bản ghi hợp lệ trong file JSONL")

    output_path.parent.mkdir(parents=True, exist_ok=True)
    header = struct.pack("<4I", BQ_XY_MAGIC, len(x_rows), in_dim, out_dim)

    with output_path.open("wb") as output:
        output.write(header)
        for row in x_rows:
            output.write(struct.pack(f"<{in_dim}f", *row))
        for row in y_rows:
            output.write(struct.pack(f"<{out_dim}f", *row))

    print(
        f"Da trich X/Y: {len(x_rows)} mau, "
        f"X={in_dim}, Y={out_dim}, file={output_path}"
    )
    return len(x_rows)


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Trich X/Y tu JSONL de tao file BQXY cho phan mem C."
    )
    parser.add_argument(
        "input",
        nargs="?",
        type=Path,
        default=Path("./distill_onco_tcm_community.jsonl"),
        help="File JSONL dau vao",
    )
    parser.add_argument(
        "output",
        nargs="?",
        type=Path,
        default=Path("./onco_tcm_xy.bin"),
        help="File nhị phân BQXY dau ra",
    )
    parser.add_argument("--in-dim", type=int, default=IN_DIM)
    parser.add_argument("--out-dim", type=int, default=OUT_DIM)
    args = parser.parse_args()

    if args.in_dim <= 0 or args.out_dim <= 0:
        parser.error("--in-dim va --out-dim phai lon hon 0")

    extract_xy(args.input, args.output, args.in_dim, args.out_dim)


if __name__ == "__main__":
    main()