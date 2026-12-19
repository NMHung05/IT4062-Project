/*
 * main.c - Luồng chính của server: mở cổng và nhận kết nối.
 * Cách chạy: ./server [cổng]   (mặc định 5500)
 */
#include "net.h"
#include "protocol.h"

#include <arpa/inet.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(int argc, char *argv[])
{
    int port = (argc > 1) ? atoi(argv[1]) : DEFAULT_PORT;

    /* Client đóng kết nối giữa chừng thì send() sinh SIGPIPE làm chết cả
     * server. Bỏ qua tín hiệu này, send() sẽ trả về -1 thay vào đó. */
    signal(SIGPIPE, SIG_IGN);

    /* In log ngay, không chờ đầy bộ đệm stdout. */
    setvbuf(stdout, NULL, _IOLBF, 0);

    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == -1) {
        perror("socket() failed");
        return 1;
    }

    /* Cho phép bind lại cổng ngay sau khi tắt server (không phải chờ TIME_WAIT). */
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

    for (;;) {
        struct sockaddr_in client_addr;
        socklen_t len = sizeof(client_addr);
        int client = accept(listener, (struct sockaddr *)&client_addr, &len);
        if (client == -1) {
            perror("accept() failed");
            continue;
        }
        net_start_client(client, &client_addr);
    }

    close(listener);
    return 0;
}
