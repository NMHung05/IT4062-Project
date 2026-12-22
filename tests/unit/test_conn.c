#include "conn.h"
#include "unity.h"

#include <arpa/inet.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define TIME_LEN 11 /* độ dài "[hh:mm:ss] " */

static conn_t st;
static FILE *out;
static char line[2 * PROTO_MAX_LINE];

void setUp(void)
{
    st.len = 0;
    out = tmpfile();
    TEST_ASSERT_NOT_NULL(out);
}

void tearDown(void)
{
    fclose(out);
}

static void feed(const char *s)
{
    conn_feed(&st, s, strlen(s), out);
}

/* Kiểm tra dòng tiếp theo đã in (bỏ phần giờ); want = NULL nếu không còn dòng nào. */
static void expect(const char *want)
{
    char *r = fgets(line, sizeof(line), out);
    if (want == NULL) {
        TEST_ASSERT_NULL(r);
        return;
    }
    TEST_ASSERT_NOT_NULL(r);
    TEST_ASSERT_EQUAL_CHAR('[', line[0]);
    TEST_ASSERT_EQUAL_CHAR(']', line[TIME_LEN - 2]);
    TEST_ASSERT_EQUAL_STRING(want, line + TIME_LEN);
}

static void test_feed_lines(void)
{
    feed("100 OK\r\n600 SEAT A05 2026-12-01 08-10 HELD\r\n141 0\r\n");
    rewind(out);
    expect("100 OK\n");
    expect(">> 600 SEAT A05 2026-12-01 08-10 HELD\n");
    expect("141 0\n");
    expect(NULL);
}

static void test_feed_split_line(void)
{
    /* Một dòng bị TCP cắt ra nhiều lần recv, kể cả giữa "\r" và "\n". */
    feed("111 2\r\nA0");
    feed("1 FR");
    feed("EE\r");
    TEST_ASSERT_EQUAL_INT(8, st.len);
    feed("\nA02 HELD\r\nA0");
    rewind(out);
    expect("111 2\n");
    expect("A01 FREE\n");
    expect("A02 HELD\n");
    expect(NULL);
    TEST_ASSERT_EQUAL_INT(2, st.len);
}

static void test_feed_long_line(void)
{
    /* Dòng dài quá bộ đệm thì cắt bớt, dòng sau vẫn đúng. */
    for (int i = 0; i < 2000; i++)
        feed("x");
    feed("\r\n100 OK\r\n");
    rewind(out);
    TEST_ASSERT_NOT_NULL(fgets(line, sizeof(line), out));
    TEST_ASSERT_EQUAL_INT(TIME_LEN + PROTO_MAX_LINE - 1 + 1, strlen(line));
    expect("100 OK\n");
    expect(NULL);
}

static void check_send(const char *cmd, const char *want)
{
    char buf[PROTO_MAX_LINE + 1];
    int fds[2];
    TEST_ASSERT_EQUAL_INT(0, socketpair(AF_UNIX, SOCK_STREAM, 0, fds));
    TEST_ASSERT_EQUAL_INT(0, conn_send(fds[0], cmd));
    int n = recv(fds[1], buf, sizeof(buf) - 1, 0);
    buf[n > 0 ? n : 0] = '\0';
    TEST_ASSERT_EQUAL_STRING(want, buf);
    close(fds[0]);
    close(fds[1]);
}

static void test_send(void)
{
    char longcmd[2000];
    check_send("ZONES\n", "ZONES\r\n");
    check_send("ZONES\r\n", "ZONES\r\n");
    check_send("ZONES", "ZONES\r\n");
    check_send("\n", "\r\n");

    memset(longcmd, 'x', sizeof(longcmd));
    longcmd[sizeof(longcmd) - 1] = '\0';
    char want[PROTO_MAX_LINE + 1];
    memset(want, 'x', PROTO_MAX_LINE - 2);
    strcpy(want + PROTO_MAX_LINE - 2, "\r\n");
    check_send(longcmd, want);

    TEST_ASSERT_EQUAL_INT(-1, conn_send(-1, "ZONES\n"));
}

static void test_open(void)
{
    /* Cổng 0: hệ điều hành tự chọn một cổng trống. */
    struct sockaddr_in addr;
    socklen_t len = sizeof(addr);
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    TEST_ASSERT_EQUAL_INT(0, bind(listener, (struct sockaddr *)&addr, sizeof(addr)));
    TEST_ASSERT_EQUAL_INT(0, listen(listener, 1));
    TEST_ASSERT_EQUAL_INT(0, getsockname(listener, (struct sockaddr *)&addr, &len));
    int port = ntohs(addr.sin_port);

    int sock = conn_open("127.0.0.1", port);
    TEST_ASSERT_TRUE(sock >= 0);
    close(sock);
    close(listener);

    TEST_ASSERT_EQUAL_INT(-1, conn_open("khong-phai-ip", port));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_feed_lines);
    RUN_TEST(test_feed_split_line);
    RUN_TEST(test_feed_long_line);
    RUN_TEST(test_send);
    RUN_TEST(test_open);
    return UNITY_END();
}
