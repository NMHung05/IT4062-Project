#include "protocol.h"

#include <arpa/inet.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define RACE_CLIENTS 50
#define NBUCKETS 100000 /* mỗi ngăn 0,01 ms */

typedef struct
{
    int id; /* 1..MAX_CLIENTS */
    int fd;
    char buf[4096];
    int len;
    char reply[PROTO_MAX_LINE];
} cli_t;

static cli_t g_cli[MAX_CLIENTS];
static const char *g_ip = "127.0.0.1";
static int g_port = DEFAULT_PORT;
static char g_day[16];

/* ---- Kết nối, gửi lệnh ---- */

static int cli_open(cli_t *c)
{
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = inet_addr(g_ip);
    addr.sin_port = htons(g_port);
    c->len = 0;
    c->fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    return connect(c->fd, (struct sockaddr *)&addr, sizeof(addr));
}

/* Đọc một dòng vào line (bỏ "\r\n"). Trả về -1 nếu mất kết nối. */
static int read_line(cli_t *c, char *line)
{
    char *end;
    while ((end = memchr(c->buf, '\n', c->len)) == NULL)
    {
        int n = recv(c->fd, c->buf + c->len, sizeof(c->buf) - c->len, 0);
        if (n <= 0)
            return -1;
        c->len += n;
    }
    int n = end - c->buf;
    memcpy(line, c->buf, n);
    line[n - 1] = '\0';
    c->len -= n + 1;
    memmove(c->buf, end + 1, c->len);
    return 0;
}

/* Gửi một lệnh, trả về mã phản hồi (0 nếu mất kết nối). Bỏ qua sự kiện 6xx. */
static int request(cli_t *c, const char *cmd)
{
    char line[PROTO_MAX_LINE];
    if (send(c->fd, cmd, strlen(cmd), 0) != (int)strlen(cmd))
        return 0;
    do
    {
        if (read_line(c, c->reply) == -1)
            return 0;
    } while (c->reply[0] == '6');

    int code = atoi(c->reply);
    if (code == 112) /* SEARCH: đọc hết các dòng dữ liệu */
        for (int n = atoi(c->reply + 4); n > 0; n--)
            if (read_line(c, line) == -1)
                return 0;
    return code;
}

static int login_all(int n)
{
    char cmd[128];
    for (int i = 0; i < n; i++)
    {
        cli_t *c = &g_cli[i];
        c->id = i + 1;
        if (cli_open(c) == -1)
        {
            perror("connect() failed");
            return -1;
        }
        sprintf(cmd, "REGISTER u%03d 123456 Stress\r\n", c->id);
        int code = request(c, cmd); /* 210: đã có từ lần chạy trước */
        sprintf(cmd, "LOGIN u%03d 123456\r\n", c->id);
        if ((code != 100 && code != 210) || request(c, cmd) != 100)
        {
            printf("u%03d không đăng nhập được: %s\n", c->id, c->reply);
            return -1;
        }
    }
    return 0;
}

/* ---- T1: tranh chấp ---- */

/* Luồng chính khóa g_start để mọi luồng cùng chờ, rồi nhả ra cho xuất phát. */
static pthread_mutex_t g_start = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER; /* bảo vệ các biến dưới */
static int g_ready;
static int g_ok, g_busy, g_other;

static void *race_thread(void *arg)
{
    cli_t *c = arg;
    char cmd[64];
    sprintf(cmd, "HOLD A05 %s 08-10\r\n", g_day);

    pthread_mutex_lock(&g_mutex);
    g_ready++;
    pthread_mutex_unlock(&g_mutex);
    pthread_mutex_lock(&g_start);
    pthread_mutex_unlock(&g_start);

    int code = request(c, cmd);

    pthread_mutex_lock(&g_mutex);
    if (code == 120)
        g_ok++;
    else if (code == 301)
        g_busy++;
    else
        g_other++;
    pthread_mutex_unlock(&g_mutex);
    return NULL;
}

static int run_race(int rounds)
{
    pthread_t tid[RACE_CLIENTS];
    int bad = 0;
    if (login_all(RACE_CLIENTS) == -1)
        return 1;

    for (int r = 1; r <= rounds; r++)
    {
        g_ready = g_ok = g_busy = g_other = 0;
        pthread_mutex_lock(&g_start);
        for (int i = 0; i < RACE_CLIENTS; i++)
            pthread_create(&tid[i], NULL, race_thread, &g_cli[i]);
        int ready = 0;
        while (ready < RACE_CLIENTS)
        {
            pthread_mutex_lock(&g_mutex);
            ready = g_ready;
            pthread_mutex_unlock(&g_mutex);
        }
        pthread_mutex_unlock(&g_start);
        for (int i = 0; i < RACE_CLIENTS; i++)
            pthread_join(tid[i], NULL);

        if (g_ok != 1 || g_busy != RACE_CLIENTS - 1)
        {
            printf("Vòng %d SAI: %d người được 120, %d người nhận 301, %d khác\n", r, g_ok, g_busy, g_other);
            bad++;
        }
        /* Người thắng trả chỗ để chạy vòng sau. */
        for (int i = 0; i < RACE_CLIENTS; i++)
            if (strncmp(g_cli[i].reply, "120 ", 4) == 0)
            {
                char cmd[64], id[16];
                sscanf(g_cli[i].reply, "120 %15s", id);
                sprintf(cmd, "RELEASE %s\r\n", id);
                request(&g_cli[i], cmd);
            }
    }
    printf("Tranh chấp: %d người cùng HOLD A05, %d vòng, %d vòng sai -> %s\n",
           RACE_CLIENTS, rounds, bad, bad == 0 ? "ĐẠT" : "KHÔNG ĐẠT");
    return bad != 0;
}

/* ---- T10: chịu tải ---- */

static double g_end;
static int g_hist[NBUCKETS]; /* số lệnh theo thời gian phản hồi */
static int g_total, g_bad;

/* Giây hiện tại theo đồng hồ không bao giờ bị chỉnh lùi. */
static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

/* Gửi lệnh và ghi lại thời gian phản hồi. */
static int timed_request(cli_t *c, const char *cmd)
{
    double start = now();
    int code = request(c, cmd);
    int i = (now() - start) * 100000; /* ngăn 0,01 ms */
    if (i >= NBUCKETS)
        i = NBUCKETS - 1;
    pthread_mutex_lock(&g_mutex);
    g_hist[i]++;
    g_total++;
    pthread_mutex_unlock(&g_mutex);
    return code;
}

static void report_bad(cli_t *c, const char *cmd)
{
    pthread_mutex_lock(&g_mutex);
    if (g_bad++ < 5)
        printf("u%03d: phản hồi lạ '%s' cho lệnh %s", c->id, c->reply, cmd);
    pthread_mutex_unlock(&g_mutex);
}

static void *load_thread(void *arg)
{
    cli_t *c = arg;
    char cmd[64], id[16];
    int code;
    for (int k = 0; now() < g_end; k++)
    {
        sprintf(cmd, "SEARCH * %s 08-10\r\n", g_day);
        code = timed_request(c, cmd);
        if (code != 112)
            report_bad(c, cmd);

        /* 100 người tranh 20 ghế khu A. */
        sprintf(cmd, "HOLD A%02d %s 08-10\r\n", (c->id + k) % 20 + 1, g_day);
        code = timed_request(c, cmd);
        if (code == 120)
        {
            sscanf(c->reply, "120 %15s", id);
            sprintf(cmd, "RELEASE %s\r\n", id);
            code = timed_request(c, cmd);
            if (code != 100 && code != 302)
                report_bad(c, cmd);
        }
        else if (code != 301 && code != 306 && code != 307)
        {
            report_bad(c, cmd);
        }
        if (code == 0)
            break; /* mất kết nối */
    }
    return NULL;
}

/* Thời gian phản hồi (ms) mà percent % số lệnh không vượt quá. */
static double percentile(int percent)
{
    long long need = (long long)g_total * percent / 100, sum = 0;
    int i;
    for (i = 0; i < NBUCKETS - 1; i++)
    {
        sum += g_hist[i];
        if (sum >= need)
            break;
    }
    return i / 100.0;
}

static int run_load(int seconds)
{
    pthread_t tid[MAX_CLIENTS];
    cli_t extra;
    if (login_all(MAX_CLIENTS) == -1)
        return 1;

    /* Kết nối thứ 101 phải bị từ chối. */
    int full = cli_open(&extra) == 0 && read_line(&extra, extra.reply) == 0 && strncmp(extra.reply, "500 ", 4) == 0;
    close(extra.fd);

    g_end = now() + seconds;
    for (int i = 0; i < MAX_CLIENTS; i++)
        pthread_create(&tid[i], NULL, load_thread, &g_cli[i]);
    for (int i = 0; i < MAX_CLIENTS; i++)
        pthread_join(tid[i], NULL);

    int ok = g_bad == 0 && full;
    printf("Chịu tải: %d kết nối trong %d giây\n", MAX_CLIENTS, seconds);
    printf("  Tổng số lệnh       : %d (%d lệnh/giây)\n", g_total, g_total / seconds);
    printf("  Thời gian phản hồi : p50 = %.2f ms, p99 = %.2f ms\n", percentile(50), percentile(99));
    printf("  Phản hồi lạ        : %d\n", g_bad);
    printf("  Kết nối thứ %d    : %s\n", MAX_CLIENTS + 1, full ? "nhận 500" : "KHÔNG nhận 500");
    printf("  -> %s\n", ok ? "ĐẠT" : "KHÔNG ĐẠT");
    return !ok;
}

int main(int argc, char *argv[])
{
    if (argc < 2 || (strcmp(argv[1], "race") != 0 && strcmp(argv[1], "load") != 0))
    {
        printf("Cách chạy: %s race|load [ip] [cổng] [số vòng|số giây]\n", argv[0]);
        return 1;
    }
    int race = strcmp(argv[1], "race") == 0;
    if (argc > 2)
        g_ip = argv[2];
    if (argc > 3)
        g_port = atoi(argv[3]);
    int n = (argc > 4) ? atoi(argv[4]) : (race ? 100 : 60);
    if (n <= 0)
        n = 1;

    signal(SIGPIPE, SIG_IGN);
    time_t t = time(NULL) + 24 * 3600;
    strftime(g_day, sizeof(g_day), "%Y-%m-%d", localtime(&t));
    return race ? run_race(n) : run_load(n);
}
