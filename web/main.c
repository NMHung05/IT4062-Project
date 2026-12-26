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
#include <time.h>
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
    case 100:
        return "Đã bỏ giữ chỗ.";
    case 121:
        return "Đặt chỗ thành công.";
    case 140:
        return "Đã vào danh sách chờ. Mở trang Chỗ của tôi để theo dõi.";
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
    case 300:
        return "Không có khu hoặc chỗ này.";
    case 301:
        return "Chỗ này vừa có người khác giữ hoặc đặt.";
    case 302:
        return "Bạn không còn giữ chỗ nào (đã hết hạn hoặc đã xử lý xong).";
    case 303:
        return "Không tìm thấy lượt đặt này (có thể đã hủy rồi).";
    case 304:
        return "Chỉ hủy được trước giờ bắt đầu ít nhất 15 phút.";
    case 305:
        return "Khung giờ không hợp lệ: thư viện mở cửa 7-21 giờ, mỗi lần tối đa 4 giờ, trong 7 ngày tới. "
               "Chỉ giữ được khung giờ chưa bắt đầu.";
    case 306:
        return "Bạn đang giữ một chỗ khác.";
    case 307:
        return "Bạn đã đặt chỗ khác trùng khung giờ này.";
    case 308:
        return "Bạn đã chờ chỗ này rồi.";
    case 309:
        return "Đang có chỗ trống, hãy bấm vào ghế xanh để giữ luôn.";
    case 311:
        return "Không tìm thấy mục chờ này.";
    case 500:
        return "Hệ thống đang quá tải, hãy thử lại sau.";
    default:
        return "Có lỗi xảy ra, hãy thử lại.";
    }
}

/* Có dấu cách thì server sẽ hiểu sai tham số nên từ chối luôn. */
static int read_account(const char *req, char *user, char *pass, int size)
{
    return form_value(req, "user", user, size) > 0 && strchr(user, ' ') == NULL && form_value(req, "pass", pass, size) > 0 && strchr(pass, ' ') == NULL;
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

/* Lấy 7 ngày chọn được và khung giờ mặc định là 2 giờ sắp tới. */
static void default_view(view_t *v, char days[][11])
{
    /* localtime() dùng biến chung nên mỗi lúc chỉ một luồng được gọi */
    static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&mutex);
    time_t now = time(NULL);
    int h1 = localtime(&now)->tm_hour + 1;
    for (int i = 0; i < DAYS_AHEAD; i++)
        format_date(date_after(now, i), days[i]);
    pthread_mutex_unlock(&mutex);

    int day = 0;
    if (h1 >= CLOSE_HOUR)
    {
        day = 1;
        h1 = OPEN_HOUR;
    }
    if (h1 < OPEN_HOUR)
        h1 = OPEN_HOUR;
    int h2 = (h1 + 2 > CLOSE_HOUR) ? CLOSE_HOUR : h1 + 2;

    strcpy(v->zone, "A");
    strcpy(v->date, days[day]);
    snprintf(v->from, sizeof(v->from), "%02d", h1);
    snprintf(v->to, sizeof(v->to), "%02d", h2);
}

/* Lấy khu, ngày, giờ từ URL hoặc form. Trả về 0 nếu thiếu. */
static int read_view(const char *params, view_t *v)
{
    return param_value(params, "zone", v->zone, sizeof(v->zone)) > 0
        && param_value(params, "date", v->date, sizeof(v->date)) > 0
        && param_value(params, "from", v->from, sizeof(v->from)) > 0
        && param_value(params, "to", v->to, sizeof(v->to)) > 0;
}

/* Quay lại trang chỗ, code là kết quả vừa thực hiện (0 nếu không cần báo gì). */
static void redirect_seats(char **out, const view_t *v, int code)
{
    char url[128];
    snprintf(url, sizeof(url), "/seats?zone=%s&date=%s&from=%s&to=%s&code=%d", v->zone, v->date, v->from, v->to, code);
    redirect(out, url, NULL);
}

/* query là phần sau dấu ? của URL, rỗng nếu không có. */
static void handle_seats(const char *cookie, const char *query, char **out)
{
    char profile[1024], zones[4096], seats[4096], cmd[64], num[8], days[DAYS_AHEAD][11];
    int refresh = param_value(query, "auto", num, sizeof(num)) > 0;
    if (session_request(cookie, "PROFILE", profile, sizeof(profile)) != 100
        || session_request(cookie, "ZONES", zones, sizeof(zones)) != 110)
    {
        redirect(out, "/", NULL); /* chưa đăng nhập hoặc phiên đã hết */
        return;
    }
    view_t v, q;
    default_view(&v, days);
    if (read_view(query, &q))
        v = q;

    snprintf(cmd, sizeof(cmd), "SEATS %s %s %s-%s", v.zone, v.date, v.from, v.to);
    int code = session_request(cookie, cmd, seats, sizeof(seats));
    if (code == 0)
    {
        redirect(out, "/", NULL);
        return;
    }

    const char *msg = "";
    web_hold_t hold;
    int expired = session_get_hold(cookie, &hold) == -1;
    if (code != 111)
    {
        msg = message_of(code);
        seats[0] = '\0';
    }
    else if (expired)
    {
        msg = message_of(302);
    }
    else if (param_value(query, "code", num, sizeof(num)) > 0 && atoi(num) != 0)
    {
        msg = message_of(atoi(num));
    }
    start_page(out);
    page_seats(out, profile, &v, days, zones, seats, &hold, refresh, msg);
}

/* Bấm vào một ghế: name là HOLD (giữ chỗ) hoặc WAIT (vào danh sách chờ). */
static void handle_seat(const char *cookie, const char *req, const char *name, char **out)
{
    char seat[8], cmd[64], reply[1024];
    web_hold_t hold;
    if (!read_view(strstr(req, "\r\n\r\n") + 4, &hold.view) || form_value(req, "seat", seat, sizeof(seat)) <= 0)
    {
        redirect(out, "/seats", NULL);
        return;
    }
    snprintf(cmd, sizeof(cmd), "%s %s %s %s-%s", name, seat, hold.view.date, hold.view.from, hold.view.to);
    int code = session_request(cookie, cmd, reply, sizeof(reply));
    if (code == 0)
    {
        redirect(out, "/", NULL);
        return;
    }
    int seconds;
    if (code == 120 && sscanf(reply, "120 %15s %d", hold.id, &seconds) == 2)
    {
        strcpy(hold.seat, seat);
        hold.expire = time(NULL) + seconds;
        session_set_hold(cookie, &hold);
        code = 0; /* khung đang giữ chỗ đã nói rõ, không cần thông báo */
    }
    redirect_seats(out, &hold.view, code);
}

/* Gửi CONFIRM hoặc RELEASE cho chỗ đang giữ. */
static void handle_finish(const char *cookie, const char *name, char **out)
{
    char cmd[64], reply[1024];
    web_hold_t hold;
    if (session_get_hold(cookie, &hold) != 1)
    {
        redirect(out, "/seats?code=302", NULL);
        return;
    }
    snprintf(cmd, sizeof(cmd), "%s %s", name, hold.id);
    int code = session_request(cookie, cmd, reply, sizeof(reply));
    if (code == 0)
    {
        redirect(out, "/", NULL);
        return;
    }
    if (code == 100 || code == 121 || code == 302)
    {
        hold.id[0] = '\0';
        session_set_hold(cookie, &hold);
    }
    redirect_seats(out, &hold.view, code);
}

static void handle_bookings(const char *cookie, const char *query, char **out)
{
    char profile[1024], bookings[8192], waits[8192], history[8192], num[8];
    if (session_request(cookie, "PROFILE", profile, sizeof(profile)) != 100
        || session_request(cookie, "MYBOOKINGS", bookings, sizeof(bookings)) != 130
        || session_request(cookie, "MYWAITS", waits, sizeof(waits)) != 141
        || session_request(cookie, "HISTORY", history, sizeof(history)) != 131)
    {
        redirect(out, "/", NULL);
        return;
    }
    const char *msg = "";
    web_hold_t hold;
    if (session_get_hold(cookie, &hold) == -1)
        msg = message_of(302);
    else if (param_value(query, "code", num, sizeof(num)) > 0)
        msg = (atoi(num) == 100) ? "Đã hủy." : message_of(atoi(num));
    start_page(out);
    page_bookings(out, profile, bookings, waits, history, &hold, msg);
}

static void handle_account(const char *cookie, const char *query, char **out)
{
    char profile[1024], num[8];
    if (session_request(cookie, "PROFILE", profile, sizeof(profile)) != 100)
    {
        redirect(out, "/", NULL);
        return;
    }
    int code = param_value(query, "code", num, sizeof(num)) > 0 ? atoi(num) : 0;
    const char *msg = "";
    if (code == 100)
        msg = "Đã lưu.";
    else if (code == 211)
        msg = "Họ tên tối đa 64 byte, mật khẩu 6-32 ký tự không dấu cách.";
    else if (code == 212)
        msg = "Sai mật khẩu cũ.";
    else if (code != 0)
        msg = message_of(code);
    start_page(out);
    page_account(out, profile, msg);
}

/* Gửi một lệnh rồi chuyển tới trang page kèm mã kết quả. */
static void run_command(const char *cookie, const char *cmd, const char *page, char **out)
{
    char url[64], reply[1024];
    int code = session_request(cookie, cmd, reply, sizeof(reply));
    if (code == 0)
    {
        redirect(out, "/", NULL);
        return;
    }
    snprintf(url, sizeof(url), "%s?code=%d", page, code);
    redirect(out, url, NULL);
}

/* Hủy lượt đặt (CANCEL) hoặc bỏ chờ (UNWAIT). */
static void handle_cancel(const char *cookie, const char *req, const char *name, char **out)
{
    char id[16], cmd[64];
    if (form_value(req, "id", id, sizeof(id)) <= 0)
    {
        redirect(out, "/bookings", NULL);
        return;
    }
    snprintf(cmd, sizeof(cmd), "%s %s", name, id);
    run_command(cookie, cmd, "/bookings", out);
}

static void handle_name(const char *cookie, const char *req, char **out)
{
    char name[128], cmd[256];
    if (form_value(req, "name", name, sizeof(name)) <= 0)
    {
        redirect(out, "/account?code=211", NULL);
        return;
    }
    snprintf(cmd, sizeof(cmd), "UPDATE_NAME %s", name);
    run_command(cookie, cmd, "/account", out);
}

static void handle_password(const char *cookie, const char *req, char **out)
{
    char old[64], new[64], cmd[256];
    if (form_value(req, "old", old, sizeof(old)) <= 0 || strchr(old, ' ') != NULL
        || form_value(req, "new", new, sizeof(new)) <= 0 || strchr(new, ' ') != NULL)
    {
        redirect(out, "/account?code=211", NULL);
        return;
    }
    snprintf(cmd, sizeof(cmd), "CHPASS %s %s", old, new);
    run_command(cookie, cmd, "/account", out);
}

/* Xử lý một request và ghi toàn bộ phản hồi HTTP vào *out. */
static void handle_request(const char *req, char **out)
{
    char method[16], url[1024], cookie[COOKIE_LEN], route[1100];
    if (sscanf(req, "%15s %1023s", method, url) != 2)
        return;
    printf("%s %s\n", method, url);
    get_cookie(req, cookie, sizeof(cookie));
    char *query = strchr(url, '?');
    if (query != NULL)
        *query++ = '\0'; /* tách /seats?zone=A thành /seats và zone=A */
    else
        query = "";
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
        handle_seats(cookie, query, out);
    }
    else if (strcmp(route, "GET /bookings") == 0)
    {
        handle_bookings(cookie, query, out);
    }
    else if (strcmp(route, "POST /cancel") == 0)
    {
        handle_cancel(cookie, req, "CANCEL", out);
    }
    else if (strcmp(route, "POST /unwait") == 0)
    {
        handle_cancel(cookie, req, "UNWAIT", out);
    }
    else if (strcmp(route, "GET /account") == 0)
    {
        handle_account(cookie, query, out);
    }
    else if (strcmp(route, "POST /name") == 0)
    {
        handle_name(cookie, req, out);
    }
    else if (strcmp(route, "POST /password") == 0)
    {
        handle_password(cookie, req, out);
    }
    else if (strcmp(route, "POST /hold") == 0)
    {
        handle_seat(cookie, req, "HOLD", out);
    }
    else if (strcmp(route, "POST /wait") == 0)
    {
        handle_seat(cookie, req, "WAIT", out);
    }
    else if (strcmp(route, "POST /confirm") == 0)
    {
        handle_finish(cookie, "CONFIRM", out);
    }
    else if (strcmp(route, "POST /release") == 0)
    {
        handle_finish(cookie, "RELEASE", out);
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
