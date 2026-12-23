#include "http.h"
#include "page.h"
#include "protocol.h"
#include "session.h"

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

static void start_page(char **out)
{
    append(out, "HTTP/1.1 200 OK\r\n"
                "Content-Type: text/html; charset=utf-8\r\n"
                "Cache-Control: no-store\r\n"
                "Connection: close\r\n\r\n");
}

/* Chuyển trình duyệt sang trang url, kèm cookie mới nếu cookie khác NULL. */
static void redirect(char **out, const char *url, const char *cookie)
{
    append(out, "HTTP/1.1 303 See Other\r\nLocation: ");
    append(out, url);
    if (cookie != NULL)
    {
        append(out, "\r\nSet-Cookie: sid=");
        append(out, cookie);
        append(out, "; Path=/; HttpOnly; SameSite=Lax");
    }
    append(out, "\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
}

static const char *message_of(int code)
{
    switch (code)
    {
    case 0:
        return "Không kết nối được tới server đặt chỗ.";
    case 210:
        return "Tên đăng nhập đã có người dùng.";
    case 211:
        return "Tên đăng nhập gồm 4-20 chữ hoặc số, mật khẩu 6-32 ký tự "
               "không dấu cách, họ tên tối đa 64 byte.";
    case 212:
        return "Sai tên đăng nhập hoặc mật khẩu.";
    case 213:
        return "Tài khoản đang đăng nhập ở nơi khác.";
    case 214:
        return "Tài khoản đã bị khóa.";
    case 500:
        return "Hệ thống đang quá tải, hãy thử lại sau.";
    default:
        return "Có lỗi xảy ra, hãy thử lại.";
    }
}

/* Có dấu cách thì server sẽ hiểu sai tham số nên từ chối luôn. */
static int read_account(const char *req, char *user, char *pass, int size)
{
    return form_value(req, "user", user, size) > 0 && strchr(user, ' ') == NULL
        && form_value(req, "pass", pass, size) > 0 && strchr(pass, ' ') == NULL;
}

static void handle_login(const char *req, char **out)
{
    char user[64], pass[64], cookie[COOKIE_LEN];
    int code = 212;
    if (read_account(req, user, pass, sizeof(user)))
        code = session_login(user, pass, cookie);

    if (code == 100)
    {
        redirect(out, "/seats", cookie);
    }
    else
    {
        start_page(out);
        page_login(out, message_of(code));
    }
}

static void handle_register(const char *req, char **out)
{
    char user[64], pass[64], name[128];
    int code = 211;
    if (read_account(req, user, pass, sizeof(user)) && form_value(req, "name", name, sizeof(name)) > 0)
        code = session_register(user, pass, name);

    start_page(out);
    page_login(out, code == 100 ? "Đăng ký thành công, mời đăng nhập." : message_of(code));
}

static void handle_seats(const char *cookie, char **out)
{
    char reply[1024];
    if (session_request(cookie, "PROFILE", reply, sizeof(reply)) != 100)
    {
        redirect(out, "/", NULL); /* chưa đăng nhập hoặc phiên đã hết */
        return;
    }
    /* 100 <user> <số lượt đặt> <họ tên> */
    int pos = 0;
    sscanf(reply, "100 %*s %*d %n", &pos);
    start_page(out);
    page_seats(out, reply + pos);
}

/* Xử lý một request và ghi toàn bộ phản hồi HTTP vào *out. */
static void handle_request(const char *req, char **out)
{
    char method[16], url[1024], cookie[COOKIE_LEN], route[1100];
    if (sscanf(req, "%15s %1023s", method, url) != 2)
        return;
    printf("%s %s\n", method, url);
    get_cookie(req, cookie, sizeof(cookie));
    snprintf(route, sizeof(route), "%s %s", method, url);

    if (strcmp(route, "GET /") == 0)
    {
        char reply[1024];
        if (session_request(cookie, "PROFILE", reply, sizeof(reply)) == 100)
        {
            redirect(out, "/seats", NULL);
        }
        else
        {
            start_page(out);
            page_login(out, "");
        }
    }
    else if (strcmp(route, "GET /seats") == 0)
    {
        handle_seats(cookie, out);
    }
    else if (strcmp(route, "POST /login") == 0)
    {
        handle_login(req, out);
    }
    else if (strcmp(route, "POST /register") == 0)
    {
        handle_register(req, out);
    }
    else if (strcmp(route, "POST /logout") == 0)
    {
        session_logout(cookie);
        redirect(out, "/", NULL);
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

    char req[8192];
    char *out = NULL;
    if (read_request(client, req, sizeof(req)) == 0)
        handle_request(req, &out);
    if (out != NULL)
    {
        send_all(client, out);
        free(out);
    }
    close(client);
    return NULL;
}

int main(int argc, char *argv[])
{
    int port = (argc > 1) ? atoi(argv[1]) : DEFAULT_WEB_PORT;
    session_init(argc > 2 ? argv[2] : "127.0.0.1", argc > 3 ? atoi(argv[3]) : DEFAULT_PORT);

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
