#include "db.h"
#include "db_booking.h"
#include "seat.h"
#include "timeslot.h"
#include "unity.h"

#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define DAY 20261225

static client_t client;
static int peer;       /* đầu socket phía người dùng */
static char out[4096]; /* phản hồi nhận được */

void setUp(void)
{
    int fds[2];
    TEST_ASSERT_EQUAL_INT(0, socketpair(AF_UNIX, SOCK_STREAM, 0, fds));
    client.fd = fds[0];
    peer = fds[1];
    TEST_ASSERT_EQUAL_INT(0, db_open(":memory:"));
    TEST_ASSERT_EQUAL_INT(0, db_load_seats());
    g_nbookings = 0;
    g_nholds = 0;
}

void tearDown(void)
{
    db_close();
    close(client.fd);
    close(peer);
}

static void add_booking(int seat, int date, int h1, int h2)
{
    booking_t b = { 1, 1, seat, date, h1, h2 };
    g_bookings[g_nbookings++] = b;
}

static void add_hold(int seat, int date, int h1, int h2)
{
    hold_t h = { 1, 1, seat, date, h1, h2, 0, 0, 0 };
    g_holds[g_nholds++] = h;
}

typedef int (*cmd_fn)(client_t *c, int argc, char *argv[]);

/* Gọi lệnh với ngày mai và đọc phản hồi vào out. */
static void run(cmd_fn fn, char *zone, char *hours)
{
    char date[16];
    int d = date_after(time(NULL), 1);
    snprintf(date, sizeof(date), "%04d-%02d-%02d", d / 10000, d / 100 % 100, d % 100);
    char *argv[] = { zone, date, hours };
    TEST_ASSERT_EQUAL_INT(0, fn(&client, 3, argv));
    int n = recv(peer, out, sizeof(out) - 1, 0);
    out[n > 0 ? n : 0] = '\0';
}

static void test_state_overlap(void)
{
    add_booking(0, DAY, 8, 10);
    TEST_ASSERT_EQUAL_INT(S_BOOKED, seat_state(0, DAY, 8, 10));
    TEST_ASSERT_EQUAL_INT(S_BOOKED, seat_state(0, DAY, 7, 9));
    TEST_ASSERT_EQUAL_INT(S_BOOKED, seat_state(0, DAY, 9, 12));
    TEST_ASSERT_EQUAL_INT(S_BOOKED, seat_state(0, DAY, 7, 11));
    TEST_ASSERT_EQUAL_INT(S_FREE, seat_state(0, DAY, 10, 12));
    TEST_ASSERT_EQUAL_INT(S_FREE, seat_state(0, DAY, 7, 8));
    TEST_ASSERT_EQUAL_INT(S_FREE, seat_state(0, DAY + 1, 8, 10));
    TEST_ASSERT_EQUAL_INT(S_FREE, seat_state(1, DAY, 8, 10));
}

static void test_state_priority(void)
{
    add_hold(0, DAY, 8, 9);
    TEST_ASSERT_EQUAL_INT(S_HELD, seat_state(0, DAY, 8, 10));
    TEST_ASSERT_EQUAL_INT(S_FREE, seat_state(0, DAY, 9, 10));
    add_booking(0, DAY, 9, 10);
    TEST_ASSERT_EQUAL_INT(S_BOOKED, seat_state(0, DAY, 8, 10));
    g_seats[0].locked = 1;
    TEST_ASSERT_EQUAL_INT(S_LOCKED, seat_state(0, DAY, 8, 10));
}

static void test_cmd_seats(void)
{
    int tomorrow = date_after(time(NULL), 1);
    add_booking(40, tomorrow, 8, 10);
    add_hold(41, tomorrow, 9, 11);
    g_seats[42].locked = 1;
    run(cmd_seats, "C", "08-10");
    TEST_ASSERT_EQUAL_STRING("111 10\r\nC01 BOOKED\r\nC02 HELD\r\nC03 LOCKED\r\nC04 FREE\r\n"
                             "C05 FREE\r\nC06 FREE\r\nC07 FREE\r\nC08 FREE\r\nC09 FREE\r\nC10 FREE\r\n", out);
}

static void test_cmd_search(void)
{
    int tomorrow = date_after(time(NULL), 1);
    for (int i = 40; i < 48; i++)
        add_booking(i, tomorrow, 8, 10);
    run(cmd_search, "C", "09-11");
    TEST_ASSERT_EQUAL_STRING("112 2\r\nC09\r\nC10\r\n", out);
    run(cmd_search, "*", "09-11");
    TEST_ASSERT_EQUAL_INT(0, strncmp(out, "112 42\r\nA01\r\n", 13));
    for (int i = 0; i < g_nseats; i++)
        g_seats[i].locked = 1;
    run(cmd_search, "*", "09-11");
    TEST_ASSERT_EQUAL_STRING("112 0\r\n", out);
}

static void test_bad_input(void)
{
    cmd_fn fns[] = { cmd_seats, cmd_search };
    for (int i = 0; i < 2; i++) {
        run(fns[i], "Z", "08-10");
        TEST_ASSERT_EQUAL_STRING("300 SEAT_NOT_FOUND\r\n", out);
        run(fns[i], "A05", "08-10");
        TEST_ASSERT_EQUAL_STRING("300 SEAT_NOT_FOUND\r\n", out);
        run(fns[i], "A", "22-23");
        TEST_ASSERT_EQUAL_STRING("305 INVALID_TIME\r\n", out);
        run(fns[i], "A", "xx");
        TEST_ASSERT_EQUAL_STRING("305 INVALID_TIME\r\n", out);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_state_overlap);
    RUN_TEST(test_state_priority);
    RUN_TEST(test_cmd_seats);
    RUN_TEST(test_cmd_search);
    RUN_TEST(test_bad_input);
    return UNITY_END();
}
