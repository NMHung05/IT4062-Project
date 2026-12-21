#include "booking.h"
#include "net.h"
#include "seat.h"
#include "timeslot.h"

#include <string.h>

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

static int find_seat(const char *id)
{
    for (int i = 0; i < g_nseats; i++)
        if (strcmp(g_seats[i].id, id) == 0)
            return i;
    return -1;
}

static int find_hold_of(int uid)
{
    for (int i = 0; i < g_nholds; i++)
        if (g_holds[i].uid == uid)
            return i;
    return -1;
}

/* Xóa phần tử i: chép phần tử cuối vào chỗ đó. */
static void remove_hold(int i)
{
    g_holds[i] = g_holds[--g_nholds];
}

/* 1 nếu uid đã đặt một chỗ khác trùng khung giờ. */
static int has_overlap_booking(int uid, int date, int h1, int h2)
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
        remove_hold(i);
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
        hold_t h = { g_next_hold_id++, c->uid, seat, date, h1, h2, time(NULL) + HOLD_SECONDS };
        g_holds[g_nholds++] = h;
        send_line(c, "120 H%d %d", h.id, HOLD_SECONDS);
    }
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
    remove_hold(i);
    send_line(c, "100 OK");
    return 0;
}
