/*
 * main.c - Client dòng lệnh: chờ đồng thời bàn phím và socket bằng select().
 * Cách chạy: ./client [ip] [cổng]   (mặc định 127.0.0.1 5500)
 */
#include "conn.h"

#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

static void print_help(void)
{
    printf("Tài khoản : REGISTER <user> <pass> <họ tên>   LOGIN <user> <pass>   LOGOUT\n"
           "            PROFILE   UPDATE_NAME <họ tên>   CHPASS <pass cũ> <pass mới>\n"
           "Xem chỗ   : ZONES   SEATS <khu> <ngày> <giờ>   SEARCH <khu|*> <ngày> <giờ>\n"
           "Đặt chỗ   : HOLD <chỗ> <ngày> <giờ>   CONFIRM <H..>   RELEASE <H..>\n"
           "            MYBOOKINGS   CANCEL <B..>   HISTORY [số dòng]\n"
           "Theo dõi  : WATCH <khu> <ngày>   UNWATCH <khu> <ngày>\n"
           "Chờ chỗ   : WAIT <chỗ|khu> <ngày> <giờ>   UNWAIT <W..>   MYWAITS\n"
           "Thoát     : QUIT\n"
           "Ví dụ     : HOLD A05 2026-12-01 08-10\n");
}

int main(int argc, char *argv[])
{
    const char *ip = (argc > 1) ? argv[1] : "127.0.0.1";
    int port = (argc > 2) ? atoi(argv[2]) : DEFAULT_PORT;

    int sock = conn_open(ip, port);
    if (sock == -1)
        return 1;
    printf("Đã kết nối tới %s:%d. Gõ help để xem các lệnh.\n", ip, port);

    conn_t st;
    st.len = 0;
    char line[PROTO_MAX_LINE], buf[PROTO_MAX_LINE];
    fd_set fdread;

    while (1) {
        FD_ZERO(&fdread);
        FD_SET(STDIN_FILENO, &fdread);
        FD_SET(sock, &fdread);
        if (select(sock + 1, &fdread, NULL, NULL, NULL) == -1) {
            perror("select() failed");
            break;
        }

        if (FD_ISSET(STDIN_FILENO, &fdread)) {
            if (fgets(line, sizeof(line), stdin) == NULL)
                break; /* Ctrl+D */
            if (strcmp(line, "help\n") == 0)
                print_help();
            else
                conn_send(sock, line);
        }

        if (FD_ISSET(sock, &fdread)) {
            int n = recv(sock, buf, sizeof(buf), 0);
            if (n <= 0) {
                printf("Đã ngắt kết nối với server.\n");
                break;
            }
            conn_feed(&st, buf, n, stdout);
        }
    }

    close(sock);
    return 0;
}
