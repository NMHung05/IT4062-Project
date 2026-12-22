#include "db.h"
#include "db_booking.h"
#include "db_user.h"
#include "seat.h"
#include "timeslot.h"
#include "waitlist.h"
#include "unity.h"

#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static client_t an, binh;
static int peer_an, peer_binh;
static int d1;          /* ngày mai, dạng số */
static char tomorrow[16];
static char out[512];

static void make_client(client_t *c, int *peer, int uid)
{
    int fds[2];
    TEST_ASSERT_EQUAL_INT(0, socketpair(AF_UNIX, SOCK_STREAM, 0, fds));
    memset(c, 0, sizeof(*c));
    c->fd = fds[0];
    c->uid = uid;
    c->logged_in = 1;
    *peer = fds[1];
}

void setUp(void)
{
    TEST_ASSERT_EQUAL_INT(0, db_open(":memory:"));
    TEST_ASSERT_EQUAL_INT(0, db_load_seats());
    g_nbookings = g_nholds = g_nwaits = 0;
    make_client(&an, &peer_an, 1);
    make_client(&binh, &peer_binh, 2);
    d1 = date_after(time(NULL), 1);
    format_date(d1, tomorrow);
}

void tearDown(void)
{
    db_close();
    close(an.fd);
    close(peer_an);
    close(binh.fd);
    close(peer_binh);
}

static const char *reply(client_t *c, int peer, int (*fn)(client_t *, int, char **), int argc, char *argv[])
{
    fn(c, argc, argv);
    int n = recv(peer, out, sizeof(out) - 1, 0);
    out[n > 0 ? n : 0] = '\0';
    return out;
}

static const char *wait_(client_t *c, int peer, char *target, char *date, char *hours)
{
    char *argv[] = { target, date, hours };
    return reply(c, peer, cmd_wait, 3, argv);
}

static const char *unwait(client_t *c, int peer, char *id)
{
    char *argv[] = { id };
    return reply(c, peer, cmd_unwait, 1, argv);
}

static const char *mywaits(client_t *c, int peer)
{
    return reply(c, peer, cmd_mywaits, 0, NULL);
}

/* Có người khác (uid 9) đang đặt ghế seat khung giờ h1-h2 ngày mai. */
static void busy(const char *seat, int h1, int h2)
{
    booking_t b = { 100 + g_nbookings, 9, find_seat(seat), d1, h1, h2 };
    g_bookings[g_nbookings++] = b;
}

/* Mã của mục chờ vừa thêm, và chuỗi "140 W<mã> <pos>" mong đợi. */
static int last_id(void)
{
    return g_waits[g_nwaits - 1].id;
}

static const char *ok_140(int pos)
{
    static char want[32];
    sprintf(want, "140 W%d %d\r\n", last_id(), pos);
    return want;
}

static void test_wait_seat(void)
{
    busy("A05", 8, 12);
    const char *r = wait_(&an, peer_an, "A05", tomorrow, "08-10");
    TEST_ASSERT_EQUAL_STRING(ok_140(1), r);
    r = wait_(&binh, peer_binh, "A05", tomorrow, "09-11");
    TEST_ASSERT_EQUAL_STRING(ok_140(2), r);
    /* 10-11 không giao với 08-10 nhưng giao với 09-11. */
    r = wait_(&an, peer_an, "A05", tomorrow, "10-11");
    TEST_ASSERT_EQUAL_STRING(ok_140(2), r);
    r = wait_(&binh, peer_binh, "A05", tomorrow, "09-10");
    TEST_ASSERT_EQUAL_STRING(ok_140(3), r);
    TEST_ASSERT_EQUAL_INT(4, g_nwaits);
    TEST_ASSERT_EQUAL_INT(find_seat("A05"), g_waits[0].seat);
    TEST_ASSERT_EQUAL_INT('A', g_waits[0].zone);
    TEST_ASSERT_EQUAL_INT(1, g_waits[0].uid);
    TEST_ASSERT_EQUAL_INT(9, g_waits[1].h1);
    TEST_ASSERT_EQUAL_INT(11, g_waits[1].h2);
}

static void test_wait_errors(void)
{
    busy("A05", 8, 10);
    TEST_ASSERT_EQUAL_STRING("300 SEAT_NOT_FOUND\r\n", wait_(&an, peer_an, "Z", tomorrow, "08-10"));
    TEST_ASSERT_EQUAL_STRING("300 SEAT_NOT_FOUND\r\n", wait_(&an, peer_an, "A99", tomorrow, "08-10"));
    TEST_ASSERT_EQUAL_STRING("305 INVALID_TIME\r\n", wait_(&an, peer_an, "A05", tomorrow, "08-13"));
    TEST_ASSERT_EQUAL_STRING("305 INVALID_TIME\r\n", wait_(&an, peer_an, "A05", "2020-01-01", "08-10"));
    TEST_ASSERT_EQUAL_STRING("305 INVALID_TIME\r\n", wait_(&an, peer_an, "A05", tomorrow, "8-10"));
    /* Chỗ trống trọn khung giờ: nên HOLD. */
    TEST_ASSERT_EQUAL_STRING("309 SEAT_AVAILABLE\r\n", wait_(&an, peer_an, "A05", tomorrow, "10-12"));
    TEST_ASSERT_EQUAL_STRING("309 SEAT_AVAILABLE\r\n", wait_(&an, peer_an, "A", tomorrow, "08-10"));
    TEST_ASSERT_EQUAL_INT(0, g_nwaits);

    const char *r = wait_(&an, peer_an, "A05", tomorrow, "08-10");
    TEST_ASSERT_EQUAL_STRING(ok_140(1), r);
    TEST_ASSERT_EQUAL_STRING("308 ALREADY_WAITING\r\n", wait_(&an, peer_an, "A05", tomorrow, "08-10"));

    /* an đã đặt chỗ khác lúc 09-10. */
    booking_t b = { 200, 1, find_seat("B01"), d1, 9, 10 };
    g_bookings[g_nbookings++] = b;
    TEST_ASSERT_EQUAL_STRING("307 OVERLAP\r\n", wait_(&an, peer_an, "A05", tomorrow, "09-10"));

    g_nwaits = MAX_WAITS;
    TEST_ASSERT_EQUAL_STRING("999 UNKNOWN_ERROR\r\n", wait_(&binh, peer_binh, "A05", tomorrow, "08-10"));
}

static void test_wait_zone(void)
{
    char seat[8];
    for (int i = 1; i <= 9; i++) {
        sprintf(seat, "C%02d", i);
        busy(seat, 13, 17);
    }
    TEST_ASSERT_EQUAL_STRING("309 SEAT_AVAILABLE\r\n", wait_(&an, peer_an, "C", tomorrow, "14-16"));
    busy("C10", 14, 15);
    const char *r = wait_(&an, peer_an, "C", tomorrow, "14-16");
    TEST_ASSERT_EQUAL_STRING(ok_140(1), r);
    TEST_ASSERT_EQUAL_INT(-1, g_waits[0].seat);
    TEST_ASSERT_EQUAL_INT('C', g_waits[0].zone);
    /* Chờ ghế C03 và chờ cả khu C là hai hàng khác nhau. */
    r = wait_(&binh, peer_binh, "C03", tomorrow, "14-16");
    TEST_ASSERT_EQUAL_STRING(ok_140(1), r);
    r = wait_(&binh, peer_binh, "C", tomorrow, "14-15");
    TEST_ASSERT_EQUAL_STRING(ok_140(2), r);
}

static void test_unwait_and_mywaits(void)
{
    char want[256], id[3][16];
    busy("A05", 8, 12);
    busy("B01", 8, 12);
    wait_(&an, peer_an, "A05", tomorrow, "08-10");
    wait_(&binh, peer_binh, "A05", tomorrow, "08-10");
    wait_(&an, peer_an, "B01", tomorrow, "10-12");
    for (int i = 0; i < 3; i++)
        sprintf(id[i], "W%d", g_waits[i].id);

    sprintf(want, "141 2\r\n%s A05 %s 08-10 1\r\n%s B01 %s 10-12 1\r\n", id[0], tomorrow, id[2], tomorrow);
    TEST_ASSERT_EQUAL_STRING(want, mywaits(&an, peer_an));
    sprintf(want, "141 1\r\n%s A05 %s 08-10 2\r\n", id[1], tomorrow);
    TEST_ASSERT_EQUAL_STRING(want, mywaits(&binh, peer_binh));

    TEST_ASSERT_EQUAL_STRING("311 WAIT_NOT_FOUND\r\n", unwait(&binh, peer_binh, id[0]));
    TEST_ASSERT_EQUAL_STRING("311 WAIT_NOT_FOUND\r\n", unwait(&an, peer_an, "H1"));
    TEST_ASSERT_EQUAL_STRING("311 WAIT_NOT_FOUND\r\n", unwait(&an, peer_an, "W99999"));
    TEST_ASSERT_EQUAL_STRING("100 OK\r\n", unwait(&an, peer_an, id[0]));
    TEST_ASSERT_EQUAL_STRING("311 WAIT_NOT_FOUND\r\n", unwait(&an, peer_an, id[0]));

    /* binh lên đầu hàng; thứ tự hai mục còn lại giữ nguyên. */
    sprintf(want, "141 1\r\n%s A05 %s 08-10 1\r\n", id[1], tomorrow);
    TEST_ASSERT_EQUAL_STRING(want, mywaits(&binh, peer_binh));
    TEST_ASSERT_EQUAL_INT(2, g_nwaits);
    TEST_ASSERT_EQUAL_INT(2, g_waits[0].uid);
    TEST_ASSERT_EQUAL_INT(1, g_waits[1].uid);
}

static void test_seat_freed_offline(void)
{
    /* Người chờ không online: không giữ hộ, mục chờ vẫn còn. */
    busy("A05", 8, 10);
    wait_(&an, peer_an, "A05", tomorrow, "08-10");
    g_nbookings = 0;
    seat_freed(find_seat("A05"), d1, 8, 10);
    TEST_ASSERT_EQUAL_INT(0, g_nholds);
    TEST_ASSERT_EQUAL_INT(1, g_nwaits);

    remove_wait_id(0); /* mã không có: bỏ qua */
    TEST_ASSERT_EQUAL_INT(1, g_nwaits);
    remove_wait_id(last_id());
    TEST_ASSERT_EQUAL_INT(0, g_nwaits);
}

static void test_expire_waits(void)
{
    /* Giả sử bây giờ là 07:30 ngày 2026-12-01. */
    struct tm t = { 0 };
    t.tm_year = 2026 - 1900;
    t.tm_mon = 11;
    t.tm_mday = 1;
    t.tm_hour = 7;
    t.tm_min = 30;
    t.tm_isdst = -1;
    time_t now = mktime(&t);

    wait_t w[] = {
        { 1, 1, 0, 'A', 20261130, 8, 10 },  /* hôm qua */
        { 2, 1, 0, 'A', 20261202, 8, 10 },
        { 3, 2, -1, 'B', 20261201, 7, 8 },  /* đã bắt đầu lúc 7 giờ */
        { 4, 2, 0, 'A', 20261201, 9, 11 },
    };
    for (int i = 0; i < 4; i++)
        g_waits[g_nwaits++] = w[i];

    expire_waits(now);
    TEST_ASSERT_EQUAL_INT(2, g_nwaits);
    TEST_ASSERT_EQUAL_INT(2, g_waits[0].id);
    TEST_ASSERT_EQUAL_INT(4, g_waits[1].id);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_wait_seat);
    RUN_TEST(test_wait_errors);
    RUN_TEST(test_wait_zone);
    RUN_TEST(test_unwait_and_mywaits);
    RUN_TEST(test_seat_freed_offline);
    RUN_TEST(test_expire_waits);
    return UNITY_END();
}
