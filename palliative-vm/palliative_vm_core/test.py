import socket, struct, time

SOCK_PATH = "/tmp/palliative_sensor.sock"
# Định dạng khớp chính xác với struct SensorFrame (__attribute__((packed)))
# < : little-endian
# I : uint32 magic (0x50414C4C)
# I : uint32 patient_hash_id
# Q : uint64 timestamp_ms
# B : uint8  resp_rate
# B : uint8  spo2
# H : uint16 heart_rate
# f : float  facial_pain_score
# f : float  agitation_index
# I : uint32 immobile_seconds
# B : uint8  posture_alert
FMT = "<IIQBBHffIB"

sock = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)

# Kịch bản 1: Bệnh nhân ổn định -> VLM không bị đánh thức
frame_ok = struct.pack(FMT, 0x50414C4C, 1001, int(time.time()*1000), 16, 97, 78, 2.0, 0.1, 600, 0)
sock.sendto(frame_ok, SOCK_PATH)

# Kịch bản 2: Nhăn mặt đau nặng (7.5/10) -> Kích hoạt WAKE_VLM
frame_pain = struct.pack(FMT, 0x50414C4C, 1001, int(time.time()*1000), 18, 96, 92, 7.5, 0.3, 900, 0)
sock.sendto(frame_pain, SOCK_PATH)