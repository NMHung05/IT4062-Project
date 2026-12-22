#include "conn.h"

#include <arpa/inet.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

int conn_open(const char *ip, int port)
{
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = inet_addr(ip);
    addr.sin_port = htons(port);

    int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == -1) {
        perror("socket() failed");
        return -1;
    }
    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("connect() failed");
        close(sock);
        return -1;
    }
    return sock;
}

int conn_send(int sock, const char *cmd)
{
    char buf[PROTO_MAX_LINE];
    int len = 0;
    while (cmd[len] != '\0' && cmd[len] != '\r' && cmd[len] != '\n' && len < (int)sizeof(buf) - 2) {
        buf[len] = cmd[len];
        len++;
    }
    buf[len++] = '\r';
    buf[len++] = '\n';

    int sent = 0;
    while (sent < len) {
        int n = send(sock, buf + sent, len - sent, 0);
        if (n <= 0)
            return -1;
        sent += n;
    }
    return 0;
}

/* In kèm giờ nhận; dòng 6xx là sự kiện nên thêm ">>". */
static void print_line(const char *line, FILE *out)
{
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    fprintf(out, "[%02d:%02d:%02d] %s%s\n", t->tm_hour, t->tm_min, t->tm_sec,
            line[0] == '6' ? ">> " : "", line);
}

void conn_feed(conn_t *st, const char *data, int n, FILE *out)
{
    for (int i = 0; i < n; i++) {
        if (data[i] == '\n') {
            st->line[st->len] = '\0';
            print_line(st->line, out);
            st->len = 0;
        } else if (data[i] != '\r' && st->len < (int)sizeof(st->line) - 1) {
            st->line[st->len++] = data[i];
        }
    }
}
