/*
 * main.c - Luồng chính của server: mở cổng và nhận kết nối.
 * Cách chạy: ./server [cổng]   (mặc định 5500)
 */
#include "db.h"
#include "db_booking.h"
#include "net.h"
#include "protocol.h"
#include "timer.h"

#include <arpa/inet.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

static int g_stop = 0;

static void on_stop(int signo)
{
    (void)signo;
    g_stop = 1;
}

int main(int argc, char *argv[])
{
    int port = (argc > 1) ? atoi(argv[1]) : DEFAULT_PORT;

    /* Không để server chết khi send() tới client đã ngắt kết nối. */
    signal(SIGPIPE, SIG_IGN);

    signal(SIGINT, on_stop);
    signal(SIGTERM, on_stop);

    /* In log ngay, không chờ đầy bộ đệm stdout. */
    setvbuf(stdout, NULL, _IOLBF, 0);

    if (db_open("data/library.db") == -1 || db_load_seats() == -1 || db_load_bookings() == -1 || timer_start() == -1)
        return 1;

    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == -1) {
        perror("socket() failed");
        return 1;
    }

    /* Cho phép dùng lại cổng ngay sau khi tắt server. */
    int opt = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(listener, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind() failed");
        return 1;
    }
    if (listen(listener, 10) == -1) {
        perror("listen() failed");
        return 1;
    }
    printf("Server đang chờ kết nối ở cổng %d\n", port);

    while (!g_stop) {
        /* Chờ tối đa 1 giây rồi quay lại kiểm tra g_stop. */
        fd_set fdread;
        FD_ZERO(&fdread);
        FD_SET(listener, &fdread);
        struct timeval tv = { 1, 0 };
        int ret = select(listener + 1, &fdread, NULL, NULL, &tv);
        if (ret <= 0)
            continue;

        struct sockaddr_in client_addr;
        socklen_t len = sizeof(client_addr);
        int client = accept(listener, (struct sockaddr *)&client_addr, &len);
        if (client == -1) {
            perror("accept() failed");
            continue;
        }
        net_start_client(client, &client_addr);
    }

    printf("Đang tắt server...\n");
    close(listener);
    net_shutdown();
    db_close();
    return 0;
}
