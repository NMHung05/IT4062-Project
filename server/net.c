#include "net.h"
#include "booking.h"
#include "dispatcher.h"
#include "protocol.h"

#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;

static client_t *g_clients = NULL; /* danh sách client đang kết nối */
static int g_nclients = 0;

/* ---- Danh sách client (gọi khi đang giữ g_lock) ---- */

static void client_add(client_t *c)
{
    c->next = g_clients;
    g_clients = c;
    g_nclients++;
}

static void client_remove(client_t *c)
{
    if (g_clients == c)
    {
        g_clients = c->next;
    }
    else
    {
        /* Tìm client đứng ngay trước c rồi nối qua c. */
        client_t *prev = g_clients;
        while (prev->next != c)
            prev = prev->next;
        prev->next = c->next;
    }
    g_nclients--;
}

client_t *net_find_user(int uid)
{
    for (client_t *c = g_clients; c != NULL; c = c->next)
        if (c->logged_in && c->uid == uid)
            return c;
    return NULL;
}

void net_send_watchers(char zone, int date, const char *line)
{
    for (client_t *c = g_clients; c != NULL; c = c->next)
        for (int i = 0; i < c->nwatch; i++)
            if (c->watch[i].zone == zone && c->watch[i].date == date)
            {
                send_line(c, line);
                break;
            }
}

/* ---- Gửi ---- */

int send_all(client_t *c, const char *buf, int len)
{
    /* send() có thể chỉ gửi được một phần, nên gửi lặp đến khi hết. */
    int sent = 0;
    while (sent < len)
    {
        int n = send(c->fd, buf + sent, len - sent, 0);
        if (n <= 0)
            return -1;
        sent += n;
    }
    return 0;
}

int send_line(client_t *c, const char *line)
{
    char buf[PROTO_MAX_LINE];
    int len = snprintf(buf, sizeof(buf), "%s\r\n", line);
    if (len >= PROTO_MAX_LINE)
        return -1; /* dòng quá dài */
    return send_all(c, buf, len);
}

/* ---- Luồng xử lý một client ---- */

static void *client_thread(void *arg)
{
    client_t *c = arg;
    char buf[PROTO_MAX_LINE];
    int quit = 0;

    while (!quit)
    {
        int n = recv(c->fd, buf, sizeof(buf) - 1, 0);
        if (n <= 0)
            break; /* client ngắt kết nối hoặc lỗi */
        buf[n] = '\0';

        /* Một lần recv có thể chứa nhiều dòng: tách theo \r và \n. */
        char *line = buf;
        for (int i = 0; i <= n && !quit; i++)
        {
            if (buf[i] == '\r' || buf[i] == '\n' || buf[i] == '\0')
            {
                buf[i] = '\0';
                quit = dispatch(c, line);
                line = buf + i + 1;
            }
        }
    }

    pthread_mutex_lock(&g_lock);
    if (c->logged_in)
    {
        c->logged_in = 0;
        release_holds_of(c->uid);
    }
    client_remove(c);
    pthread_mutex_unlock(&g_lock);

    printf("[-] %s:%d ngắt kết nối\n", c->ip, c->port);
    close(c->fd);
    free(c);
    return NULL;
}

void net_start_client(int fd, const struct sockaddr_in *addr)
{
    client_t *c = calloc(1, sizeof(*c));
    if (c == NULL)
    {
        close(fd);
        return;
    }
    c->fd = fd;
    inet_ntop(AF_INET, &addr->sin_addr, c->ip, sizeof(c->ip));
    c->port = ntohs(addr->sin_port);

    pthread_mutex_lock(&g_lock);
    if (g_nclients >= MAX_CLIENTS)
    {
        send_line(c, "500 SERVER_BUSY");
        pthread_mutex_unlock(&g_lock);
        printf("[!] %s:%d bị từ chối: đủ %d kết nối\n", c->ip, c->port, MAX_CLIENTS);
        close(fd);
        free(c);
        return;
    }
    client_add(c);
    pthread_mutex_unlock(&g_lock);

    printf("[+] %s:%d đã kết nối\n", c->ip, c->port);

    pthread_t tid;
    if (pthread_create(&tid, NULL, client_thread, c) != 0)
    {
        pthread_mutex_lock(&g_lock);
        client_remove(c);
        pthread_mutex_unlock(&g_lock);
        close(fd);
        free(c);
        return;
    }
    pthread_detach(tid); /* luồng tự giải phóng khi kết thúc */
}

void net_shutdown(void)
{
    /* Không nhả khóa: các luồng client dừng lại ở g_lock, không đụng vào
     * dữ liệu dùng chung nữa trong lúc chương trình kết thúc. */
    pthread_mutex_lock(&g_lock);
    for (client_t *c = g_clients; c != NULL; c = c->next)
        send_line(c, "690 KICKED SHUTDOWN");
}
