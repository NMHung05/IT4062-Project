#include "booking.h"
#include "db.h"
#include "db_booking.h"
#include "db_user.h"
#include "seat.h"
#include "timeslot.h"
#include "unity.h"

#include <stdio.h>
#include <sys/socket.h>
#include <string.h>
#include <unistd.h>

static client_t an, binh;
static int peer_an, peer_binh;
static char tomorrow[16];
static char out[256];

static void make_client(client_t *c, int *peer, int uid)
{
    int fds[2];
    TEST_ASSERT_EQUAL_INT(0, socketpair(AF_UNIX, SOCK_STREAM, 0, fds));
    c->fd = fds[0];
    c->uid = uid;
    c->logged_in = 1;
    *peer = fds[1];
}

void setUp(void)
{
    TEST_ASSERT_EQUAL_INT(0, db_open(":memory:"));
    TEST_ASSERT_EQUAL_INT(0, db_load_seats());
    TEST_ASSERT_EQUAL_INT(0, db_create_user("binhtran", "x", "Bình")); /* id 2, admin là id 1 */
    g_nbookings = 0;
    g_nholds = 0;
    make_client(&an, &peer_an, 1);
    make_client(&binh, &peer_binh, 2);
    int d = date_after(time(NULL), 1);
    snprintf(tomorrow, sizeof(tomorrow), "%04d-%02d-%02d", d / 10000, d / 100 % 100, d % 100);
}

void tearDown(void)
{
    db_close();
    close(an.fd);
    close(peer_an);
    close(binh.fd);
    close(peer_binh);
}

/* Gửi HOLD hoặc RELEASE và trả về phản hồi. */
static const char *hold(client_t *c, int peer, char *seat, char *date, char *hours)
{
    char *argv[] = { seat, date, hours };
    cmd_hold(c, 3, argv);
    int n = recv(peer, out, sizeof(out) - 1, 0);
    out[n > 0 ? n : 0] = '\0';
    return out;
}

static const char *confirm(client_t *c, int peer, char *id)
{
    char *argv[] = { id };
    cmd_confirm(c, 1, argv);
    int n = recv(peer, out, sizeof(out) - 1, 0);
    out[n > 0 ? n : 0] = '\0';
    return out;
}

static const char *mybookings(client_t *c, int peer)
{
    cmd_mybookings(c, 0, NULL);
    int n = recv(peer, out, sizeof(out) - 1, 0);
    out[n > 0 ? n : 0] = '\0';
    return out;
}

static const char *cancel(client_t *c, int peer, char *id)
{
    char *argv[] = { id };
    cmd_cancel(c, 1, argv);
    int n = recv(peer, out, sizeof(out) - 1, 0);
    out[n > 0 ? n : 0] = '\0';
    return out;
}

static const char *history(client_t *c, int peer, char *n)
{
    char *argv[] = { n };
    cmd_history(c, n == NULL ? 0 : 1, argv);
    int r = recv(peer, out, sizeof(out) - 1, 0);
    out[r > 0 ? r : 0] = '\0';
    return out;
}

static int count_rows(const char *sql)
{
    sqlite3_stmt *st;
    sqlite3_prepare_v2(g_db, sql, -1, &st, NULL);
    sqlite3_step(st);
    int n = sqlite3_column_int(st, 0);
    sqlite3_finalize(st);
    return n;
}

static const char *release(client_t *c, int peer, char *id)
{
    char *argv[] = { id };
    cmd_release(c, 1, argv);
    int n = recv(peer, out, sizeof(out) - 1, 0);
    out[n > 0 ? n : 0] = '\0';
    return out;
}

static void test_parse_id(void)
{
    TEST_ASSERT_EQUAL_INT(12, parse_id("H12", 'H'));
    TEST_ASSERT_EQUAL_INT(0, parse_id("B12", 'H'));
    TEST_ASSERT_EQUAL_INT(0, parse_id("H", 'H'));
    TEST_ASSERT_EQUAL_INT(0, parse_id("12", 'H'));
    TEST_ASSERT_EQUAL_INT(0, parse_id("H1x", 'H'));
    TEST_ASSERT_EQUAL_INT(0, parse_id("H1234567890", 'H'));
}

static void test_hold_and_conflict(void)
{
    TEST_ASSERT_EQUAL_STRING("120 H1 60\r\n", hold(&an, peer_an, "A05", tomorrow, "08-10"));
    TEST_ASSERT_EQUAL_INT(1, g_nholds);
    TEST_ASSERT_EQUAL_INT(S_HELD, seat_state(4, date_after(time(NULL), 1), 9, 10));
    TEST_ASSERT_EQUAL_STRING("301 SEAT_UNAVAILABLE\r\n", hold(&binh, peer_binh, "A05", tomorrow, "09-11"));
    TEST_ASSERT_EQUAL_STRING("120 H2 60\r\n", hold(&binh, peer_binh, "A05", tomorrow, "10-12"));
    TEST_ASSERT_EQUAL_STRING("306 HOLD_LIMIT\r\n", hold(&an, peer_an, "A06", tomorrow, "08-10"));
}

static void test_hold_errors(void)
{
    TEST_ASSERT_EQUAL_STRING("300 SEAT_NOT_FOUND\r\n", hold(&an, peer_an, "Z99", tomorrow, "08-10"));
    TEST_ASSERT_EQUAL_STRING("305 INVALID_TIME\r\n", hold(&an, peer_an, "A05", tomorrow, "20-22"));
    TEST_ASSERT_EQUAL_STRING("305 INVALID_TIME\r\n", hold(&an, peer_an, "A05", "2020-01-01", "08-10"));
    TEST_ASSERT_EQUAL_STRING("305 INVALID_TIME\r\n", hold(&an, peer_an, "A05", tomorrow, "8-10"));

    booking_t b = { 1, 1, 10, date_after(time(NULL), 1), 9, 11 };
    g_bookings[g_nbookings++] = b;
    TEST_ASSERT_EQUAL_STRING("307 OVERLAP\r\n", hold(&an, peer_an, "A05", tomorrow, "08-10"));
    TEST_ASSERT_EQUAL_STRING("301 SEAT_UNAVAILABLE\r\n", hold(&binh, peer_binh, "A11", tomorrow, "08-10"));

    g_seats[5].locked = 1;
    TEST_ASSERT_EQUAL_STRING("301 SEAT_UNAVAILABLE\r\n", hold(&binh, peer_binh, "A06", tomorrow, "08-10"));
    TEST_ASSERT_EQUAL_INT(0, g_nholds);
}

static void test_release(void)
{
    /* Mã giữ chỗ tăng dần qua các test, nên lấy mã từ phản hồi. */
    char id[16], wrong[16];
    sscanf(hold(&an, peer_an, "A05", tomorrow, "08-10"), "120 %15s", id);
    hold(&binh, peer_binh, "A06", tomorrow, "08-10");
    snprintf(wrong, sizeof(wrong), "X%s", id + 1);

    TEST_ASSERT_EQUAL_STRING("302 HOLD_NOT_FOUND\r\n", release(&binh, peer_binh, id));
    TEST_ASSERT_EQUAL_STRING("302 HOLD_NOT_FOUND\r\n", release(&an, peer_an, wrong));
    TEST_ASSERT_EQUAL_STRING("100 OK\r\n", release(&an, peer_an, id));
    TEST_ASSERT_EQUAL_STRING("302 HOLD_NOT_FOUND\r\n", release(&an, peer_an, id));
    TEST_ASSERT_EQUAL_INT(1, g_nholds);
    TEST_ASSERT_EQUAL_INT(2, g_holds[0].uid);
    TEST_ASSERT_EQUAL_INT(0, strncmp(hold(&an, peer_an, "A05", tomorrow, "08-10"), "120 H", 5));
}

static void test_release_holds_of(void)
{
    hold(&an, peer_an, "A05", tomorrow, "08-10");
    release_holds_of(2);
    TEST_ASSERT_EQUAL_INT(1, g_nholds);
    release_holds_of(1);
    TEST_ASSERT_EQUAL_INT(0, g_nholds);
}

static void test_expire_holds(void)
{
    hold(&an, peer_an, "A05", tomorrow, "08-10");
    hold(&binh, peer_binh, "A06", tomorrow, "08-10");
    time_t t = g_holds[0].expire;
    g_holds[1].expire = t + 30;

    expire_holds(t - HOLD_WARN - 1); /* còn 11 giây: chưa cảnh báo */
    TEST_ASSERT_EQUAL_INT(0, g_holds[0].warned);
    expire_holds(t - HOLD_WARN);
    TEST_ASSERT_EQUAL_INT(1, g_holds[0].warned);
    TEST_ASSERT_EQUAL_INT(0, g_holds[1].warned);

    expire_holds(t); /* lượt của an hết hạn, lượt của binh còn */
    TEST_ASSERT_EQUAL_INT(1, g_nholds);
    TEST_ASSERT_EQUAL_INT(2, g_holds[0].uid);
    TEST_ASSERT_EQUAL_INT(0, strncmp(hold(&an, peer_an, "A05", tomorrow, "08-10"), "120 H", 5));

    expire_holds(t + 100);
    TEST_ASSERT_EQUAL_INT(0, g_nholds);
}

static void test_confirm(void)
{
    char id[16];
    sscanf(hold(&an, peer_an, "A05", tomorrow, "08-10"), "120 %15s", id);
    TEST_ASSERT_EQUAL_STRING("302 HOLD_NOT_FOUND\r\n", confirm(&binh, peer_binh, id));
    TEST_ASSERT_EQUAL_STRING("302 HOLD_NOT_FOUND\r\n", confirm(&an, peer_an, "H999"));
    TEST_ASSERT_EQUAL_STRING("121 B1\r\n", confirm(&an, peer_an, id));
    TEST_ASSERT_EQUAL_STRING("302 HOLD_NOT_FOUND\r\n", confirm(&an, peer_an, id));

    TEST_ASSERT_EQUAL_INT(0, g_nholds);
    TEST_ASSERT_EQUAL_INT(1, g_nbookings);
    TEST_ASSERT_EQUAL_INT(S_BOOKED, seat_state(g_bookings[0].seat, g_bookings[0].date, 9, 10));
    TEST_ASSERT_EQUAL_INT(1, count_rows("SELECT COUNT(*) FROM bookings WHERE user_id = 1 AND seat_id = 'A05'"));
    TEST_ASSERT_EQUAL_INT(2, count_rows("SELECT COUNT(*) FROM booking_slots WHERE booking_id = 1"));

    /* Đã đặt thì không giữ được chỗ khác trùng giờ, người khác không giữ được chỗ đó. */
    TEST_ASSERT_EQUAL_STRING("307 OVERLAP\r\n", hold(&an, peer_an, "A06", tomorrow, "09-11"));
    TEST_ASSERT_EQUAL_STRING("301 SEAT_UNAVAILABLE\r\n", hold(&binh, peer_binh, "A05", tomorrow, "09-10"));
}

static void test_confirm_expired(void)
{
    char id[16];
    sscanf(hold(&an, peer_an, "A05", tomorrow, "08-10"), "120 %15s", id);
    g_holds[0].expire = time(NULL); /* hết hạn nhưng luồng hẹn giờ chưa xóa */
    TEST_ASSERT_EQUAL_STRING("302 HOLD_NOT_FOUND\r\n", confirm(&an, peer_an, id));
    TEST_ASSERT_EQUAL_INT(0, g_nbookings);
}

static void test_insert_rollback(void)
{
    int d = date_after(time(NULL), 1);
    TEST_ASSERT_EQUAL_INT(1, db_insert_booking(1, "A05", d, 8, 10));
    /* Trùng giờ 9 với lượt trên: cả transaction bị hủy. */
    TEST_ASSERT_EQUAL_INT(-1, db_insert_booking(2, "A05", d, 9, 11));
    TEST_ASSERT_EQUAL_INT(1, count_rows("SELECT COUNT(*) FROM bookings"));
    TEST_ASSERT_EQUAL_INT(2, count_rows("SELECT COUNT(*) FROM booking_slots"));
    /* Sau rollback vẫn ghi tiếp được. */
    TEST_ASSERT_EQUAL_INT(2, db_insert_booking(2, "A05", d, 10, 12)); /* rollback trả lại cả mã 2 */
}

static void test_load_bookings(void)
{
    int d = date_after(time(NULL), 1);
    db_insert_booking(2, "B03", d, 13, 15);
    db_insert_booking(1, "A01", 20200101, 8, 9); /* ngày cũ: không nạp */
    sqlite3_exec(g_db, "INSERT INTO bookings (user_id, seat_id, date, start_hour, end_hour, status) "
                       "VALUES (1, 'A02', '2099-01-01', 8, 9, 'CANCELLED')", NULL, NULL, NULL);

    TEST_ASSERT_EQUAL_INT(0, db_load_bookings());
    TEST_ASSERT_EQUAL_INT(1, g_nbookings);
    booking_t *b = &g_bookings[0];
    TEST_ASSERT_EQUAL_INT(1, b->id);
    TEST_ASSERT_EQUAL_INT(2, b->uid);
    TEST_ASSERT_EQUAL_STRING("B03", g_seats[b->seat].id);
    TEST_ASSERT_EQUAL_INT(d, b->date);
    TEST_ASSERT_EQUAL_INT(13, b->h1);
    TEST_ASSERT_EQUAL_INT(15, b->h2);
}

static void test_mybookings(void)
{
    int d1 = date_after(time(NULL), 1), d2 = date_after(time(NULL), 2);
    char s1[16], s2[16], want[256];
    format_date(d1, s1);
    format_date(d2, s2);

    TEST_ASSERT_EQUAL_STRING("130 0\r\n", mybookings(&an, peer_an));
    db_insert_booking(1, "B02", d2, 7, 8);    /* B1 */
    db_insert_booking(1, "A05", d1, 13, 15);  /* B2 */
    db_insert_booking(2, "A06", d1, 8, 10);   /* B3: của binh */
    db_insert_booking(1, "C10", d1, 8, 10);   /* B4 */
    db_insert_booking(1, "A01", 20200101, 8, 9);
    sqlite3_exec(g_db, "UPDATE bookings SET status = 'CANCELLED' WHERE id = 1", NULL, NULL, NULL);

    /* Sắp theo ngày rồi giờ; bỏ lượt của người khác, lượt đã hủy, lượt ngày cũ. */
    sprintf(want, "130 2\r\nB4 C10 %s 08-10\r\nB2 A05 %s 13-15\r\n", s1, s1);
    TEST_ASSERT_EQUAL_STRING(want, mybookings(&an, peer_an));
    sprintf(want, "130 1\r\nB3 A06 %s 08-10\r\n", s1);
    TEST_ASSERT_EQUAL_STRING(want, mybookings(&binh, peer_binh));
}

static void test_my_bookings_today(void)
{
    /* Giả sử hôm nay là d, bây giờ là 10 giờ: lượt 08-10 đã kết thúc, lượt 09-11 thì chưa. */
    int d = date_after(time(NULL), 1);
    booking_t list[4];
    db_insert_booking(1, "A01", d, 8, 10);
    db_insert_booking(1, "A02", d, 10, 11);
    db_insert_booking(2, "A03", d, 9, 11);
    TEST_ASSERT_EQUAL_INT(1, db_my_bookings(1, d, 10, list, 4));
    TEST_ASSERT_EQUAL_INT(2, list[0].id);
    TEST_ASSERT_EQUAL_INT(1, db_my_bookings(2, d, 10, list, 4));
    TEST_ASSERT_EQUAL_INT(0, db_my_bookings(2, d, 11, list, 4));
    TEST_ASSERT_EQUAL_INT(2, db_my_bookings(1, d, 7, list, 4));
    TEST_ASSERT_EQUAL_INT(1, db_my_bookings(1, d, 7, list, 1)); /* không vượt quá max */
}

static void test_cancel(void)
{
    char id[16];
    sscanf(hold(&an, peer_an, "A05", tomorrow, "08-10"), "120 %15s", id);
    TEST_ASSERT_EQUAL_STRING("121 B1\r\n", confirm(&an, peer_an, id));

    TEST_ASSERT_EQUAL_STRING("303 BOOKING_NOT_FOUND\r\n", cancel(&binh, peer_binh, "B1"));
    TEST_ASSERT_EQUAL_STRING("303 BOOKING_NOT_FOUND\r\n", cancel(&an, peer_an, "H1"));
    TEST_ASSERT_EQUAL_STRING("303 BOOKING_NOT_FOUND\r\n", cancel(&an, peer_an, "B9"));
    TEST_ASSERT_EQUAL_STRING("100 OK\r\n", cancel(&an, peer_an, "B1"));
    TEST_ASSERT_EQUAL_STRING("303 BOOKING_NOT_FOUND\r\n", cancel(&an, peer_an, "B1"));

    TEST_ASSERT_EQUAL_INT(0, g_nbookings);
    TEST_ASSERT_EQUAL_INT(1, count_rows("SELECT COUNT(*) FROM bookings WHERE id = 1 AND status = 'CANCELLED' "
                                        "AND updated_at IS NOT NULL"));
    TEST_ASSERT_EQUAL_INT(0, count_rows("SELECT COUNT(*) FROM booking_slots"));
    TEST_ASSERT_EQUAL_STRING("130 0\r\n", mybookings(&an, peer_an));

    /* Chỗ đã trống lại: người khác giữ và đặt được, DB không báo trùng. */
    sscanf(hold(&binh, peer_binh, "A05", tomorrow, "08-10"), "120 %15s", id);
    TEST_ASSERT_EQUAL_STRING("121 B2\r\n", confirm(&binh, peer_binh, id));
}

static void test_cancel_too_late(void)
{
    /* Lượt đặt hôm qua đã qua giờ bắt đầu; 304 trả về trước khi chạm DB. */
    booking_t b = { 7, 1, 0, date_after(time(NULL), -1), 8, 10 };
    g_bookings[g_nbookings++] = b;
    TEST_ASSERT_EQUAL_STRING("304 TOO_LATE_TO_CANCEL\r\n", cancel(&an, peer_an, "B7"));
    TEST_ASSERT_EQUAL_INT(1, g_nbookings);
}

static void test_history(void)
{
    int d1 = date_after(time(NULL), 1);
    char s1[16], want[256];
    format_date(d1, s1);

    TEST_ASSERT_EQUAL_STRING("131 0\r\n", history(&an, peer_an, NULL));
    db_insert_booking(1, "A01", 20200101, 8, 9);  /* B1: ngày cũ, còn BOOKED -> DONE */
    db_insert_booking(1, "A02", 20200101, 13, 15); /* B2 */
    db_insert_booking(1, "A03", d1, 8, 10);        /* B3: sắp tới, không hiện */
    db_insert_booking(1, "A04", d1, 13, 14);       /* B4: hủy -> CANCELLED */
    db_insert_booking(2, "A05", 20200101, 8, 9);   /* B5: của binh */
    db_cancel_booking(4, 1);

    sprintf(want, "131 3\r\nB4 A04 %s 13-14 CANCELLED\r\nB2 A02 2020-01-01 13-15 DONE\r\n"
                  "B1 A01 2020-01-01 08-09 DONE\r\n", s1);
    TEST_ASSERT_EQUAL_STRING(want, history(&an, peer_an, NULL));
    sprintf(want, "131 1\r\nB4 A04 %s 13-14 CANCELLED\r\n", s1);
    TEST_ASSERT_EQUAL_STRING(want, history(&an, peer_an, "1"));
    TEST_ASSERT_EQUAL_INT(0, strncmp("131 3\r\n", history(&an, peer_an, "999"), 7));

    TEST_ASSERT_EQUAL_STRING("200 BAD_COMMAND\r\n", history(&an, peer_an, "0"));
    TEST_ASSERT_EQUAL_STRING("200 BAD_COMMAND\r\n", history(&an, peer_an, "1000"));
    TEST_ASSERT_EQUAL_STRING("200 BAD_COMMAND\r\n", history(&an, peer_an, "-1"));
    TEST_ASSERT_EQUAL_STRING("200 BAD_COMMAND\r\n", history(&an, peer_an, "5x"));
}

static void test_history_complements_mybookings(void)
{
    /* Mỗi lượt nằm ở đúng một trong hai danh sách, tại mọi giờ trong ngày. */
    int d = date_after(time(NULL), 1);
    booking_t list[8];
    history_t hist[8];
    db_insert_booking(1, "A01", d, 8, 10);
    db_insert_booking(1, "A02", d, 10, 11);
    db_insert_booking(1, "A03", d, 13, 17);
    for (int hour = 0; hour < 24; hour++) {
        int upcoming = db_my_bookings(1, d, hour, list, 8);
        int past = db_history(1, d, hour, hist, 8);
        TEST_ASSERT_EQUAL_INT(3, upcoming + past);
    }
    TEST_ASSERT_EQUAL_INT(2, db_history(1, d, 11, hist, 8)); /* 08-10 và 10-11 đã xong */
    TEST_ASSERT_EQUAL_INT(0, hist[0].cancelled);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_parse_id);
    RUN_TEST(test_hold_and_conflict);
    RUN_TEST(test_hold_errors);
    RUN_TEST(test_release);
    RUN_TEST(test_release_holds_of);
    RUN_TEST(test_expire_holds);
    RUN_TEST(test_confirm);
    RUN_TEST(test_confirm_expired);
    RUN_TEST(test_insert_rollback);
    RUN_TEST(test_load_bookings);
    RUN_TEST(test_mybookings);
    RUN_TEST(test_my_bookings_today);
    RUN_TEST(test_cancel);
    RUN_TEST(test_cancel_too_late);
    RUN_TEST(test_history);
    RUN_TEST(test_history_complements_mybookings);
    return UNITY_END();
}
