#include "palliative_core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>

static volatile sig_atomic_t keep_running = 1;
static int sock_fd = -1;

static void handle_signal(int sig) {
    (void)sig;
    keep_running = 0;
}

// Hàm kích hoạt VLM (gửi tín hiệu sang tiến trình Ollama/vLLM hoặc socket điều phối)
static void dispatch_to_vlm_agent(const SensorFrame *frame, const EvalResult *res) {
    // Tại đây bạn có thể ghi vào một Unix socket khác của Python LangGraph/Ollama
    // hoặc kích hoạt chụp frame độ phân giải cao gửi vào Gemma 4 E4B.
    fprintf(stderr, "[WAKE_VLM] Triggering multimodal inference -> %s\n", res->summary);
    (void)frame;
}

static void dispatch_red_flag_alarm(const SensorFrame *frame, const EvalResult *res) {
    // Bỏ qua độ trễ VLM, đẩy cảnh báo trực tiếp ra cổng khẩn cấp
    fprintf(stderr, "[RED_FLAG_ALERT] Immediate clinical intervention -> %s\n", res->summary);
    (void)frame;
}

int main(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    palliative_core_init();

    // Xóa file socket cũ nếu tồn tại
    unlink(PALLIATIVE_SOCK_PATH);

    sock_fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    if (sock_fd < 0) {
        perror("socket(AF_UNIX)");
        return EXIT_FAILURE;
    }

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, PALLIATIVE_SOCK_PATH, sizeof(addr.sun_path) - 1);

    if (bind(sock_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(sock_fd);
        return EXIT_FAILURE;
    }

    // Phân quyền chỉ cho owner và group được ghi vào socket (bảo mật dữ liệu y tế)
    chmod(PALLIATIVE_SOCK_PATH, 0660);

    printf("[palliative_edge_daemon] Listening on %s (Frame size: %zu bytes)\n",
           PALLIATIVE_SOCK_PATH, sizeof(SensorFrame));

    SensorFrame frame;
    while (keep_running) {
        ssize_t n = recvfrom(sock_fd, &frame, sizeof(frame), 0, NULL, NULL);
        if (n < 0) {
            if (errno == EINTR) continue;
            perror("recvfrom");
            break;
        }

        if (n != sizeof(SensorFrame)) {
            fprintf(stderr, "[WARN] Dropped malformed packet (%zd bytes)\n", n);
            continue;
        }

        // Chạy luật phác đồ từ thư viện tĩnh libpalliative_vm_core.a
        EvalResult res = palliative_evaluate_frame(&frame);

        switch (res.action) {
            case TRIAGE_RED_FLAG:
                dispatch_red_flag_alarm(&frame, &res);
                dispatch_to_vlm_agent(&frame, &res);
                break;
            case TRIAGE_WAKE_VLM:
                dispatch_to_vlm_agent(&frame, &res);
                break;
            case TRIAGE_WATCH:
                printf("[WATCH] %s\n", res.summary);
                break;
            case TRIAGE_NORMAL:
            default:
                // Giữ VLM ở trạng thái nghỉ để tiết kiệm VRAM/điện năng
                break;
        }
    }

    close(sock_fd);
    unlink(PALLIATIVE_SOCK_PATH);
    printf("[palliative_edge_daemon] Clean shutdown.\n");
    return EXIT_SUCCESS;
}