#include "protocol.h"
#include "unity.h"

#include <arpa/inet.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

typedef struct
{
    int fd;
    char buf[8192];
    int len;
} cli_t;

static pid_t server_pid = -1;
static int port;
static char day[16]; /* ngày mai */
static char msg[256];
static cli_t a, b;

/* ---- Client giả ---- */

static int cli_open(cli_t *c)
{
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    addr.sin_port = htons(port);
    c->len = 0;
    c->fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (connect(c->fd, (struct sockaddr *)&addr, sizeof(addr)) == -1)
    {
        close(c->fd);
        return -1;
    }
    return 0;
}

static void cli_send(cli_t *c, const char *data)
{
    TEST_ASSERT_EQUAL_INT(strlen(data), send(c->fd, data, strlen(data), 0));
}

/* Đọc một dòng (bỏ "\r\n"). NULL nếu server đóng kết nối hoặc quá 5 giây. */
static const char *cli_line(cli_t *c)
{
    static char line[PROTO_MAX_LINE];
    char *end;
    while ((end = memchr(c->buf, '\n', c->len)) == NULL)
    {
        fd_set fdread;
        FD_ZERO(&fdread);
        FD_SET(c->fd, &fdread);
        struct timeval tv = {5, 0};
        if (select(c->fd + 1, &fdread, NULL, NULL, &tv) <= 0)
            return NULL;
        int n = recv(c->fd, c->buf + c->len, sizeof(c->buf) - c->len, 0);
        if (n <= 0)
            return NULL;
        c->len += n;
    }
    int n = end - c->buf; /* gồm cả '\r' */
    memcpy(line, c->buf, n);
    line[n - 1] = '\0';
    c->len -= n + 1;
    memmove(c->buf, end + 1, c->len);
    return line;
}

static void expect(cli_t *c, const char *want)
{
    const char *line = cli_line(c);
    TEST_ASSERT_NOT_NULL_MESSAGE(line, want);
    TEST_ASSERT_EQUAL_STRING(want, line);
}

static void login(cli_t *c, const char *user)
{
    TEST_ASSERT_EQUAL_INT(0, cli_open(c));
    sprintf(msg, "REGISTER %s 123456 Nguyễn Văn An\r\nLOGIN %s 123456\r\n", user, user);
    cli_send(c, msg);
    expect(c, "100 OK");
    expect(c, "100 OK USER");
}

/* ---- Bật, tắt server ---- */

static void start_server(void)
{
    char arg[16];
    port++;
    sprintf(arg, "%d", port);
    fflush(stdout);
    server_pid = fork();
    if (server_pid == 0)
    {
        freopen("server.log", "a", stdout);
        execl("../server", "../server", arg, (char *)NULL);
        _exit(127);
    }
    for (int i = 0; i < 50; i++)
    {
        struct timeval tv = {0, 100000};
        select(0, NULL, NULL, NULL, &tv); /* chờ 0,1 giây rồi thử kết nối */
        cli_t c;
        if (cli_open(&c) == 0)
        {
            cli_send(&c, "QUIT\r\n");
            const char *line = cli_line(&c);
            close(c.fd);
            if (line != NULL)
                return;
        }
    }
    TEST_FAIL_MESSAGE("Server không khởi động được");
}

/* Tắt bằng SIGTERM, server phải thoát bình thường. */
static void stop_server(void)
{
    int status;
    kill(server_pid, SIGTERM);
    waitpid(server_pid, &status, 0);
    server_pid = -1;
    TEST_ASSERT_TRUE(WIFEXITED(status));
    TEST_ASSERT_EQUAL_INT(0, WEXITSTATUS(status));
}

void setUp(void)
{
    remove("data/library.db");
    remove("data/library.db-wal");
    remove("data/library.db-shm");
    start_server();
}

void tearDown(void)
{
    if (server_pid != -1)
        stop_server();
}

/* ---- Các test ---- */

static void test_commands(void)
{
    TEST_ASSERT_EQUAL_INT(0, cli_open(&a));
    cli_send(&a, "foo\r\nZONES\r\nLOGIN x\r\n\r\n  logout\r\nLOGIN a b c d\r\n");
    expect(&a, "200 BAD_COMMAND");
    expect(&a, "201 NOT_LOGGED_IN");
    expect(&a, "200 BAD_COMMAND");
    expect(&a, "201 NOT_LOGGED_IN");
    expect(&a, "200 BAD_COMMAND");

    /* Họ tên được chứa dấu cách; nhiều lệnh trong một gói trả lời đúng thứ tự. */
    cli_send(&a, "register annguyen 123456  Nguyễn Văn An\r\nLOGIN annguyen 123456\r\nPROFILE\r\nZONES\r\nQUIT\r\n");
    expect(&a, "100 OK");
    expect(&a, "100 OK USER");
    expect(&a, "100 annguyen 0 Nguyễn Văn An");
    expect(&a, "110 3");
    expect(&a, "A 20 Khu yên tĩnh");
    expect(&a, "B 20 Khu học nhóm");
    expect(&a, "C 10 Khu máy tính");
    expect(&a, "100 BYE");
    TEST_ASSERT_NULL(cli_line(&a)); /* server đóng kết nối */
    close(a.fd);
}

static void test_wrong_password(void)
{
    TEST_ASSERT_EQUAL_INT(0, cli_open(&a));
    for (int i = 0; i < 5; i++)
    {
        cli_send(&a, "LOGIN admin sai\r\n");
        expect(&a, "212 WRONG_CREDENTIALS");
    }
    expect(&a, "690 KICKED WRONG_PASSWORD");
    TEST_ASSERT_NULL(cli_line(&a));
    close(a.fd);
}

static void test_booking_flow(void)
{
    login(&a, "annguyen");
    login(&b, "binhtran");

    /* Một tài khoản chỉ đăng nhập ở một nơi. */
    cli_t c;
    TEST_ASSERT_EQUAL_INT(0, cli_open(&c));
    cli_send(&c, "LOGIN annguyen 123456\r\n");
    expect(&c, "213 ACCOUNT_IN_USE");
    close(c.fd);

    sprintf(msg, "WATCH A %s\r\n", day);
    cli_send(&b, msg);
    expect(&b, "100 OK");

    sprintf(msg, "HOLD A05 %s 08-10\r\n", day);
    cli_send(&a, msg);
    expect(&a, "120 H1 60");
    sprintf(msg, "600 SEAT A05 %s 08-10 HELD", day);
    expect(&b, msg);

    sprintf(msg, "HOLD A05 %s 09-11\r\nWAIT A05 %s 08-10\r\n", day, day);
    cli_send(&b, msg);
    expect(&b, "301 SEAT_UNAVAILABLE");
    expect(&b, "140 W1 1");

    /* An bỏ giữ: chỗ chuyển thẳng cho Bình, không có 600 FREE. */
    cli_send(&a, "RELEASE H1\r\n");
    expect(&a, "100 OK");
    sprintf(msg, "620 WAIT_READY W1 H2 A05 %s 08-10 60", day);
    expect(&b, msg);
    cli_send(&b, "CONFIRM H2\r\n");
    expect(&b, "121 B1");
    sprintf(msg, "600 SEAT A05 %s 08-10 BOOKED", day);
    expect(&b, msg);

    /* An giữ chỗ khác rồi mất kết nối: chỗ được trả lại. */
    sprintf(msg, "HOLD A06 %s 08-10\r\n", day);
    cli_send(&a, msg);
    expect(&a, "120 H3 60");
    sprintf(msg, "600 SEAT A06 %s 08-10 HELD", day);
    expect(&b, msg);
    close(a.fd);
    sprintf(msg, "600 SEAT A06 %s 08-10 FREE", day);
    expect(&b, msg);
    close(b.fd);
}

static void test_restart(void)
{
    login(&a, "annguyen");
    sprintf(msg, "HOLD B01 %s 13-15\r\nCONFIRM H1\r\n", day);
    cli_send(&a, msg);
    expect(&a, "120 H1 60");
    expect(&a, "121 B1");

    stop_server();
    expect(&a, "690 KICKED SHUTDOWN");
    close(a.fd);

    start_server();
    TEST_ASSERT_EQUAL_INT(0, cli_open(&a));
    cli_send(&a, "LOGIN annguyen 123456\r\nMYBOOKINGS\r\n");
    expect(&a, "100 OK USER");
    expect(&a, "130 1");
    sprintf(msg, "B1 B01 %s 13-15", day);
    expect(&a, msg);
    close(a.fd);
}

static void test_server_busy(void)
{
    static cli_t c[MAX_CLIENTS];
    sleep(1); /* chờ server bỏ kết nối thử lúc khởi động */
    for (int i = 0; i < MAX_CLIENTS; i++)
    {
        TEST_ASSERT_EQUAL_INT(0, cli_open(&c[i]));
        cli_send(&c[i], "ZONES\r\n");
        expect(&c[i], "201 NOT_LOGGED_IN");
    }
    TEST_ASSERT_EQUAL_INT(0, cli_open(&a));
    expect(&a, "500 SERVER_BUSY");
    TEST_ASSERT_NULL(cli_line(&a));
    close(a.fd);
    for (int i = 0; i < MAX_CLIENTS; i++)
        close(c[i].fd);
}

int main(int argc, char *argv[])
{
    if (argc != 2 || chdir(argv[1]) == -1 || chdir("itest") == -1)
    {
        printf("Cách chạy: %s <thư mục build>\n", argv[0]);
        return 1;
    }
    signal(SIGPIPE, SIG_IGN);
    port = 20000 + getpid() % 10000;
    time_t t = time(NULL) + 24 * 3600;
    strftime(day, sizeof(day), "%Y-%m-%d", localtime(&t));

    UNITY_BEGIN();
    RUN_TEST(test_commands);
    RUN_TEST(test_wrong_password);
    RUN_TEST(test_booking_flow);
    RUN_TEST(test_restart);
    RUN_TEST(test_server_busy);
    return UNITY_END();
}
