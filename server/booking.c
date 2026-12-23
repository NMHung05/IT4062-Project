#include "booking.h"
#include "db_booking.h"
#include "net.h"
#include "seat.h"
#include "timeslot.h"
#include "waitlist.h"
#include "watch.h"

#include <stdio.h>
#include <string.h>

#define MAX_LIST 128 /* số dòng tối đa của MYBOOKINGS, HISTORY */
#define HISTORY_DEFAULT 20

static int g_next_hold_id = 1;

int parse_id(const char *s, char prefix)
{
    if (s[0] != prefix || s[1] == '\0' || strlen(s) > 9)
        return 0;
    int id = 0;
    for (int i = 1; s[i] != '\0'; i++) {
        if (s[i] < '0' || s[i] > '9')
            return 0;
        id = id * 10 + (s[i] - '0');
    }
    return id;
}

int find_hold_of(int uid)
{
    for (int i = 0; i < g_nholds; i++)
        if (g_holds[i].uid == uid)
            return i;
    return -1;
}

int add_hold(int uid, int seat, int date, int h1, int h2, int wait_id)
{
    hold_t h = { g_next_hold_id++, uid, seat, date, h1, h2, time(NULL) + HOLD_SECONDS, 0, wait_id };
    g_holds[g_nholds++] = h;
    return h.id;
}

/* Xóa phần tử i: chép phần tử cuối vào chỗ đó. */
static void remove_hold(int i)
{
    g_holds[i] = g_holds[--g_nholds];
}

/* Bỏ lượt giữ i (và mục chờ sinh ra nó), chuyển chỗ cho người chờ kế tiếp. */
static void free_hold(int i)
{
    hold_t h = g_holds[i];
    remove_hold(i);
    remove_wait_id(h.wait_id);
    seat_freed(h.seat, h.date, h.h1, h.h2);
}

static int find_booking(int id, int uid)
{
    for (int i = 0; i < g_nbookings; i++)
        if (g_bookings[i].id == id && g_bookings[i].uid == uid)
            return i;
    return -1;
}

int has_overlap_booking(int uid, int date, int h1, int h2)
{
    for (int i = 0; i < g_nbookings; i++) {
        booking_t *b = &g_bookings[i];
        if (b->uid == uid && b->date == date && b->h1 < h2 && h1 < b->h2)
            return 1;
    }
    return 0;
}

void release_holds_of(int uid)
{
    int i = find_hold_of(uid);
    if (i != -1)
        free_hold(i);
}

void expire_holds(time_t now)
{
    char line[64];
    int i = 0;
    while (i < g_nholds) {
        hold_t *h = &g_holds[i];
        client_t *c = net_find_user(h->uid);
        if (now >= h->expire) {
            if (c != NULL) {
                snprintf(line, sizeof(line), "610 HOLD_EXPIRED H%d", h->id);
                send_line(c, line);
            }
            free_hold(i); /* phần tử cuối được chép vào i, nên không tăng i */
            continue;
        }
        if (!h->warned && h->expire - now <= HOLD_WARN) {
            h->warned = 1;
            if (c != NULL) {
                snprintf(line, sizeof(line), "611 HOLD_WARNING H%d %d", h->id, (int)(h->expire - now));
                send_line(c, line);
            }
        }
        i++;
    }
}

/* HOLD <chỗ> <ngày> <HH-HH> */
int cmd_hold(client_t *c, int argc, char *argv[])
{
    (void)argc;
    int seat = find_seat(argv[0]);
    int date = parse_date(argv[1]);
    int h1, h2;

    if (seat == -1)
        send_line(c, "300 SEAT_NOT_FOUND");
    else if (!parse_hours(argv[2], &h1, &h2) || !slot_bookable(date, h1, h2, time(NULL)))
        send_line(c, "305 INVALID_TIME");
    else if (find_hold_of(c->uid) != -1)
        send_line(c, "306 HOLD_LIMIT");
    else if (has_overlap_booking(c->uid, date, h1, h2))
        send_line(c, "307 OVERLAP");
    else if (seat_state(seat, date, h1, h2) != S_FREE)
        send_line(c, "301 SEAT_UNAVAILABLE");
    else if (g_nholds == MAX_HOLDS)
        send_line(c, "999 UNKNOWN_ERROR");
    else {
        /* Kiểm tra và thêm lượt giữ trong cùng một lần giữ g_lock,
         * nên hai người không thể cùng giữ một chỗ. */
        int id = add_hold(c->uid, seat, date, h1, h2, 0);
        char line[64];
        snprintf(line, sizeof(line), "120 H%d %d", id, HOLD_SECONDS);
        send_line(c, line);
        notify_seat(seat, date, h1, h2, "HELD");
    }
    return 0;
}

/* CONFIRM <hold_id> */
int cmd_confirm(client_t *c, int argc, char *argv[])
{
    (void)argc;
    int id = parse_id(argv[0], 'H');
    int i = find_hold_of(c->uid);
    /* Lượt đã quá hạn mà luồng hẹn giờ chưa kịp xóa cũng coi như không còn. */
    if (i == -1 || g_holds[i].id != id || time(NULL) >= g_holds[i].expire) {
        send_line(c, "302 HOLD_NOT_FOUND");
        return 0;
    }

    hold_t h = g_holds[i];
    int bid = -1;
    if (g_nbookings < MAX_BOOKINGS)
        bid = db_insert_booking(h.uid, g_seats[h.seat].id, h.date, h.h1, h.h2);
    if (bid == -1) {
        send_line(c, "999 UNKNOWN_ERROR");
        return 0;
    }

    /* Ghi DB xong mới sửa RAM, để RAM và DB luôn khớp nhau. */
    remove_hold(i);
    remove_wait_id(h.wait_id);
    booking_t b = { bid, h.uid, h.seat, h.date, h.h1, h.h2 };
    g_bookings[g_nbookings++] = b;
    char line[32];
    snprintf(line, sizeof(line), "121 B%d", bid);
    send_line(c, line);
    notify_seat(b.seat, b.date, b.h1, b.h2, "BOOKED");
    return 0;
}

/* RELEASE <hold_id> */
int cmd_release(client_t *c, int argc, char *argv[])
{
    (void)argc;
    int id = parse_id(argv[0], 'H');
    int i = find_hold_of(c->uid);
    if (i == -1 || g_holds[i].id != id) {
        send_line(c, "302 HOLD_NOT_FOUND");
        return 0;
    }
    send_line(c, "100 OK");
    free_hold(i);
    return 0;
}

/* MYBOOKINGS */
int cmd_mybookings(client_t *c, int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    time_t now = time(NULL);
    booking_t list[MAX_LIST];
    int n = db_my_bookings(c->uid, date_after(now, 0), localtime(&now)->tm_hour, list, MAX_LIST);
    if (n == -1) {
        send_line(c, "999 UNKNOWN_ERROR");
        return 0;
    }

    /* Mỗi dòng dưới 40 byte nên buf đủ cho MAX_LIST dòng. */
    char buf[MAX_LIST * 40 + 16];
    char d[16];
    int len = sprintf(buf, "130 %d\r\n", n);
    for (int i = 0; i < n; i++) {
        format_date(list[i].date, d);
        len += sprintf(buf + len, "B%d %s %s %02d-%02d\r\n",
                       list[i].id, g_seats[list[i].seat].id, d, list[i].h1, list[i].h2);
    }
    send_all(c, buf, len);
    return 0;
}

/* CANCEL <booking_id> */
int cmd_cancel(client_t *c, int argc, char *argv[])
{
    (void)argc;
    int i = find_booking(parse_id(argv[0], 'B'), c->uid);
    if (i == -1) {
        send_line(c, "303 BOOKING_NOT_FOUND");
        return 0;
    }
    booking_t *b = &g_bookings[i];
    if (!can_cancel(b->date, b->h1, time(NULL))) {
        send_line(c, "304 TOO_LATE_TO_CANCEL");
        return 0;
    }
    if (db_cancel_booking(b->id, c->uid) == -1) {
        send_line(c, "999 UNKNOWN_ERROR");
        return 0;
    }
    booking_t old = *b;
    g_bookings[i] = g_bookings[--g_nbookings];
    send_line(c, "100 OK");
    seat_freed(old.seat, old.date, old.h1, old.h2);
    return 0;
}

/* HISTORY [n] */
int cmd_history(client_t *c, int argc, char *argv[])
{
    int max = HISTORY_DEFAULT;
    if (argc == 1) {
        /* n gồm 1 đến 3 chữ số, lớn hơn 0; quá MAX_LIST thì lấy MAX_LIST. */
        max = 0;
        for (int i = 0; argv[0][i] != '\0'; i++) {
            if (i == 3 || argv[0][i] < '0' || argv[0][i] > '9') {
                max = 0;
                break;
            }
            max = max * 10 + (argv[0][i] - '0');
        }
        if (max == 0) {
            send_line(c, "200 BAD_COMMAND");
            return 0;
        }
        if (max > MAX_LIST)
            max = MAX_LIST;
    }

    time_t now = time(NULL);
    history_t list[MAX_LIST];
    int n = db_history(c->uid, date_after(now, 0), localtime(&now)->tm_hour, list, max);
    if (n == -1) {
        send_line(c, "999 UNKNOWN_ERROR");
        return 0;
    }

    char buf[MAX_LIST * 50 + 16];
    char d[16];
    int len = sprintf(buf, "131 %d\r\n", n);
    for (int i = 0; i < n; i++) {
        booking_t *b = &list[i].b;
        format_date(b->date, d);
        len += sprintf(buf + len, "B%d %s %s %02d-%02d %s\r\n", b->id, g_seats[b->seat].id, d,
                       b->h1, b->h2, list[i].cancelled ? "CANCELLED" : "DONE");
    }
    send_all(c, buf, len);
    return 0;
}
