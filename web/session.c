#include "session.h"

#include <arpa/inet.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define MAX_SESSIONS 90
#define SESSION_IDLE 600
#define REPLY_TIMEOUT 5 /* giây */

typedef struct
{
    char cookie[COOKIE_LEN];
    char user[32];
    int sock;
    time_t last; /* lần dùng gần nhất */
    web_hold_t hold;
} session_t;

static struct sockaddr_in g_addr;
static session_t g_sessions[MAX_SESSIONS];
static int g_nsessions = 0;
static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER; /* bảo vệ g_sessions */

/* ---- Nói chuyện với server đặt chỗ ---- */

void session_init(const char *ip, int port)
{
    memset(&g_addr, 0, sizeof(g_addr));
    g_addr.sin_family = AF_INET;
    g_addr.sin_addr.s_addr = inet_addr(ip);
    g_addr.sin_port = htons(port);
}

static int server_connect(void)
{
    int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock != -1 && connect(sock, (struct sockaddr *)&g_addr, sizeof(g_addr)) == -1)
    {
        perror("connect() failed");
        close(sock);
        return -1;
    }
    return sock;
}

/* Đọc một ký tự, chờ tối đa REPLY_TIMEOUT giây để web không treo theo server. */
static int read_char(int sock, char *ch)
{
    fd_set fdread;
    FD_ZERO(&fdread);
    FD_SET(sock, &fdread);
    struct timeval tv = {REPLY_TIMEOUT, 0};
    if (select(sock + 1, &fdread, NULL, NULL, &tv) <= 0)
        return -1;
    return recv(sock, ch, 1, 0) == 1 ? 0 : -1;
}

/* Đọc từng ký tự đến hết dòng, nên không đọc lấn sang dòng sau. */
static int read_line(int sock, char *line, int size)
{
    int len = 0;
    char ch;
    while (read_char(sock, &ch) == 0)
    {
        if (ch == '\n')
        {
            line[len] = '\0';
            return len;
        }
        if (ch != '\r' && len < size - 1)
            line[len++] = ch;
    }
    return -1;
}

/* Cập nhật chỗ đang giữ theo sự kiện 6xx của server. */
static void read_event(const char *line, web_hold_t *hold)
{
    char wait_id[16], id[16], seat[8], date[11], hours[6];
    int seconds;

    if (sscanf(line, "620 WAIT_READY %15s %15s %7s %10s %5s %d", wait_id, id, seat, date, hours, &seconds) == 6
        && strlen(hours) == 5)
    {
        /* Đến lượt trong danh sách chờ: server đã giữ chỗ cho người này. */
        strcpy(hold->id, id);
        strcpy(hold->seat, seat);
        snprintf(hold->view.zone, sizeof(hold->view.zone), "%c", seat[0]);
        strcpy(hold->view.date, date);
        hours[2] = '\0'; /* tách 08-10 */
        strcpy(hold->view.from, hours);
        strcpy(hold->view.to, hours + 3);
        hold->expire = time(NULL) + seconds;
    }
    else if (sscanf(line, "611 HOLD_WARNING %15s %d", id, &seconds) == 2 && strcmp(id, hold->id) == 0)
    {
        if (time(NULL) + seconds < hold->expire)
            hold->expire = time(NULL) + seconds;
    }
    else if (sscanf(line, "610 HOLD_EXPIRED %15s", id) == 1 && strcmp(id, hold->id) == 0)
    {
        hold->expire = 0;
    }
}

/* Gửi một lệnh và đọc trọn phản hồi. Trả về mã phản hồi, 0 nếu mất kết nối.
 * Sự kiện nhận được trong lúc chờ được ghi vào *hold. */
static int server_request(int sock, const char *cmd, char *reply, int size, web_hold_t *hold)
{
    char line[1024];
    int len = strlen(cmd);
    if (send(sock, cmd, len, 0) != len || send(sock, "\r\n", 2, 0) != 2)
        return 0;

    do
    {
        if (read_line(sock, line, sizeof(line)) == -1)
            return 0;
        if (hold != NULL)
            read_event(line, hold);
    } while (line[0] == '6');
    snprintf(reply, size, "%s", line);

    int code = atoi(line);
    if (code == 110 || code == 111 || code == 112 || code == 130 || code == 131 || code == 141)
    {
        for (int n = atoi(line + 4); n > 0; n--)
        {
            if (read_line(sock, line, sizeof(line)) == -1)
                return 0;
            int used = strlen(reply);
            snprintf(reply + used, size - used, "\n%s", line);
        }
    }
    return code;
}

/* ---- Phiên (các hàm static gọi khi đang giữ g_mutex) ---- */

static void remove_session(int i)
{
    close(g_sessions[i].sock);
    g_sessions[i] = g_sessions[--g_nsessions];
}

/* Gửi LOGOUT để server trả chỗ đang giữ ngay, không chờ phát hiện mất kết nối. */
static void logout_session(int i)
{
    char reply[64];
    server_request(g_sessions[i].sock, "LOGOUT", reply, sizeof(reply), NULL);
    remove_session(i);
}

static int find_session(const char *cookie)
{
    for (int i = 0; i < g_nsessions; i++)
        if (strcmp(g_sessions[i].cookie, cookie) == 0)
            return i;
    return -1;
}

static void remove_idle_sessions(void)
{
    time_t now = time(NULL);
    int i = 0;
    while (i < g_nsessions)
    {
        if (now - g_sessions[i].last > SESSION_IDLE)
            logout_session(i);
        else
            i++;
    }
}

/* Cookie phải không đoán được, nên lấy từ /dev/urandom thay vì rand(). */
static int make_cookie(char *cookie)
{
    unsigned char r[(COOKIE_LEN - 1) / 2];
    FILE *f = fopen("/dev/urandom", "rb");
    if (f == NULL)
        return -1;
    int n = fread(r, 1, sizeof(r), f);
    fclose(f);
    for (int i = 0; i < n; i++)
        sprintf(cookie + 2 * i, "%02x", r[i]);
    return n == sizeof(r) ? 0 : -1;
}

int session_register(const char *user, const char *pass, const char *name)
{
    char cmd[512], reply[64];
    int sock = server_connect();
    if (sock == -1)
        return 0;
    snprintf(cmd, sizeof(cmd), "REGISTER %s %s %s", user, pass, name);
    int code = server_request(sock, cmd, reply, sizeof(reply), NULL);
    close(sock);
    return code;
}

int session_login(const char *user, const char *pass, char *cookie)
{
    char cmd[256], reply[64];
    int sock = server_connect();
    if (sock == -1)
        return 0;
    snprintf(cmd, sizeof(cmd), "LOGIN %s %s", user, pass);
    int code = server_request(sock, cmd, reply, sizeof(reply), NULL);

    pthread_mutex_lock(&g_mutex);
    remove_idle_sessions();
    if (code == 213)
    {
        /* Đúng mật khẩu nhưng còn phiên web cũ: thoát phiên cũ rồi đăng nhập lại. */
        for (int i = 0; i < g_nsessions; i++)
            if (strcmp(g_sessions[i].user, user) == 0)
            {
                logout_session(i);
                code = server_request(sock, cmd, reply, sizeof(reply), NULL);
                break;
            }
    }
    if (code == 100 && (g_nsessions == MAX_SESSIONS || make_cookie(cookie) == -1))
        code = 500;
    if (code == 100)
    {
        session_t *s = &g_sessions[g_nsessions++];
        strcpy(s->cookie, cookie);
        snprintf(s->user, sizeof(s->user), "%s", user);
        s->sock = sock;
        s->last = time(NULL);
        s->hold.id[0] = '\0';
    }
    pthread_mutex_unlock(&g_mutex);

    if (code != 100)
        close(sock);
    return code;
}

int session_request(const char *cookie, const char *cmd, char *reply, int size)
{
    int code = 0;
    pthread_mutex_lock(&g_mutex);
    remove_idle_sessions();
    int i = find_session(cookie);
    if (i != -1)
    {
        g_sessions[i].last = time(NULL);
        code = server_request(g_sessions[i].sock, cmd, reply, size, &g_sessions[i].hold);
        if (code == 0)
            remove_session(i); /* server đã tắt hoặc ngắt kết nối */
    }
    pthread_mutex_unlock(&g_mutex);
    return code;
}

void session_set_hold(const char *cookie, const web_hold_t *hold)
{
    pthread_mutex_lock(&g_mutex);
    int i = find_session(cookie);
    if (i != -1)
        g_sessions[i].hold = *hold;
    pthread_mutex_unlock(&g_mutex);
}

int session_get_hold(const char *cookie, web_hold_t *hold)
{
    int ret = 0;
    hold->id[0] = '\0';
    pthread_mutex_lock(&g_mutex);
    int i = find_session(cookie);
    if (i != -1 && g_sessions[i].hold.id[0] != '\0')
    {
        ret = 1;
        if (time(NULL) >= g_sessions[i].hold.expire)
        {
            g_sessions[i].hold.id[0] = '\0';
            ret = -1;
        }
        *hold = g_sessions[i].hold;
    }
    pthread_mutex_unlock(&g_mutex);
    return ret;
}

void session_logout(const char *cookie)
{
    pthread_mutex_lock(&g_mutex);
    int i = find_session(cookie);
    if (i != -1)
        logout_session(i);
    pthread_mutex_unlock(&g_mutex);
}
