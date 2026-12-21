#include "db.h"
#include "db_booking.h"
#include "timeslot.h"
#include "watch.h"
#include "unity.h"

#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static client_t an;
static int peer;
static char out[256];
static char day[DAYS_AHEAD + 1][16]; /* day[i]: hôm nay + i ngày */

void setUp(void)
{
    TEST_ASSERT_EQUAL_INT(0, db_open(":memory:"));
    TEST_ASSERT_EQUAL_INT(0, db_load_seats());
    int fds[2];
    TEST_ASSERT_EQUAL_INT(0, socketpair(AF_UNIX, SOCK_STREAM, 0, fds));
    memset(&an, 0, sizeof(an));
    an.fd = fds[0];
    an.logged_in = 1;
    peer = fds[1];
    for (int i = 0; i <= DAYS_AHEAD; i++)
        format_date(date_after(time(NULL), i), day[i]);
}

void tearDown(void)
{
    db_close();
    close(an.fd);
    close(peer);
}

static const char *call(int (*fn)(client_t *, int, char **), char *zone, char *date)
{
    char *argv[] = { zone, date };
    fn(&an, 2, argv);
    int n = recv(peer, out, sizeof(out) - 1, 0);
    out[n > 0 ? n : 0] = '\0';
    return out;
}

static void test_watch(void)
{
    TEST_ASSERT_EQUAL_STRING("100 OK\r\n", call(cmd_watch, "A", day[0]));
    TEST_ASSERT_EQUAL_STRING("100 OK\r\n", call(cmd_watch, "A", day[0])); /* lặp lại */
    TEST_ASSERT_EQUAL_INT(1, an.nwatch);
    TEST_ASSERT_EQUAL_INT('A', an.watch[0].zone);
    TEST_ASSERT_EQUAL_INT(date_after(time(NULL), 0), an.watch[0].date);

    TEST_ASSERT_EQUAL_STRING("300 SEAT_NOT_FOUND\r\n", call(cmd_watch, "Z", day[0]));
    TEST_ASSERT_EQUAL_STRING("300 SEAT_NOT_FOUND\r\n", call(cmd_watch, "AB", day[0]));
    TEST_ASSERT_EQUAL_STRING("305 INVALID_TIME\r\n", call(cmd_watch, "A", day[DAYS_AHEAD]));
    TEST_ASSERT_EQUAL_STRING("305 INVALID_TIME\r\n", call(cmd_watch, "A", "2026-13-01"));
    TEST_ASSERT_EQUAL_INT(1, an.nwatch);
}

static void test_watch_limit(void)
{
    TEST_ASSERT_EQUAL_STRING("100 OK\r\n", call(cmd_watch, "A", day[0]));
    TEST_ASSERT_EQUAL_STRING("100 OK\r\n", call(cmd_watch, "B", day[0]));
    TEST_ASSERT_EQUAL_STRING("100 OK\r\n", call(cmd_watch, "A", day[6]));
    TEST_ASSERT_EQUAL_STRING("100 OK\r\n", call(cmd_watch, "C", day[3]));
    TEST_ASSERT_EQUAL_STRING("310 WATCH_LIMIT\r\n", call(cmd_watch, "C", day[4]));
    TEST_ASSERT_EQUAL_STRING("100 OK\r\n", call(cmd_watch, "B", day[0])); /* đã có: vẫn 100 */
    TEST_ASSERT_EQUAL_INT(MAX_WATCH, an.nwatch);
}

static void test_unwatch(void)
{
    call(cmd_watch, "A", day[0]);
    call(cmd_watch, "B", day[1]);
    call(cmd_watch, "C", day[2]);
    TEST_ASSERT_EQUAL_STRING("100 OK\r\n", call(cmd_unwatch, "A", day[0]));
    TEST_ASSERT_EQUAL_INT(2, an.nwatch);
    TEST_ASSERT_EQUAL_STRING("100 OK\r\n", call(cmd_unwatch, "A", day[0])); /* không có: vẫn 100 */
    TEST_ASSERT_EQUAL_STRING("100 OK\r\n", call(cmd_unwatch, "x", "rac"));
    TEST_ASSERT_EQUAL_INT(2, an.nwatch);
    /* Còn đúng B ngày 1 và C ngày 2. */
    TEST_ASSERT_EQUAL_INT('B' + 'C', an.watch[0].zone + an.watch[1].zone);
    call(cmd_unwatch, "B", day[1]);
    call(cmd_unwatch, "C", day[2]);
    TEST_ASSERT_EQUAL_INT(0, an.nwatch);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_watch);
    RUN_TEST(test_watch_limit);
    RUN_TEST(test_unwatch);
    return UNITY_END();
}
