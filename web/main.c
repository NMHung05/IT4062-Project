#include "page.h"

#include <arpa/inet.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define DEFAULT_WEB_PORT 8080

static void send_all(int client, const char *buf)
{
    int len = strlen(buf), sent = 0;
    while (sent < len)
    {
        int n = send(client, buf + sent, len - sent, 0);
        if (n <= 0)
            return;
        sent += n;
    }
}

/* Xử lý một request và ghi toàn bộ phản hồi HTTP vào *out. */
static void handle_request(const char *method, const char *url, char **out)
{
    if (strcmp(method, "GET") == 0 && strcmp(url, "/") == 0)
    {
        append(out, "HTTP/1.1 200 OK\r\n"
                    "Content-Type: text/html; charset=utf-8\r\n"
                    "Connection: close\r\n\r\n");
        page_login(out);
    }
    else
    {
        append(out, "HTTP/1.1 404 Not Found\r\n"
                    "Content-Type: text/plain; charset=utf-8\r\n"
                    "Connection: close\r\n\r\n"
                    "Không tìm thấy trang.");
    }
}

static void *client_thread(void *arg)
{
    int client = *(int *)arg;
    free(arg);

    char buf[8192], method[16], url[1024];
    int n = recv(client, buf, sizeof(buf) - 1, 0);
    if (n > 0)
    {
        buf[n] = '\0';
        if (sscanf(buf, "%15s %1023s", method, url) == 2)
        {
            char *out = NULL;
            printf("%s %s\n", method, url);
            handle_request(method, url, &out);
            send_all(client, out);
            free(out);
        }
    }
    close(client);
    return NULL;
}

int main(int argc, char *argv[])
{
    int port = (argc > 1) ? atoi(argv[1]) : DEFAULT_WEB_PORT;

    /* Trình duyệt đóng kết nối giữa chừng không được làm chết web server. */
    signal(SIGPIPE, SIG_IGN);

    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == -1)
    {
        perror("socket() failed");
        return 1;
    }
    int opt = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);
    if (bind(listener, (struct sockaddr *)&addr, sizeof(addr)) == -1)
    {
        perror("bind() failed");
        return 1;
    }
    if (listen(listener, 10) == -1)
    {
        perror("listen() failed");
        return 1;
    }
    printf("Mở trình duyệt: http://localhost:%d\n", port);

    while (1)
    {
        int client = accept(listener, NULL, NULL);
        if (client == -1)
        {
            perror("accept() failed");
            continue;
        }
        int *arg = malloc(sizeof(int));
        pthread_t tid;
        *arg = client;
        if (pthread_create(&tid, NULL, client_thread, arg) != 0)
        {
            close(client);
            free(arg);
            continue;
        }
        pthread_detach(tid);
    }
}
