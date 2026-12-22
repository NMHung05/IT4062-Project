#include "seat.h"
#include "net.h"
#include "timeslot.h"

#include <stdio.h>
#include <string.h>

/* Đủ cho phản hồi dài nhất: MAX_SEATS dòng, mỗi dòng không quá 16 byte. */
#define REPLY_SIZE 4096

zone_t g_zones[MAX_ZONES];
int g_nzones = 0;
seat_t g_seats[MAX_SEATS];
int g_nseats = 0;
booking_t g_bookings[MAX_BOOKINGS];
int g_nbookings = 0;
wait_t g_waits[MAX_WAITS];
int g_nwaits = 0;
hold_t g_holds[MAX_HOLDS];
int g_nholds = 0;

/* Cùng thứ tự với seat_state_t */
static const char *STATE_NAMES[] = { "FREE", "HELD", "BOOKED", "LOCKED" };

static int count_seats(char zone)
{
    int n = 0;
    for (int i = 0; i < g_nseats; i++)
        if (g_seats[i].zone == zone)
            n++;
    return n;
}

/* ZONES */
int cmd_zones(client_t *c, int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    char buf[REPLY_SIZE];
    int len = sprintf(buf, "110 %d\r\n", g_nzones);
    for (int i = 0; i < g_nzones; i++)
        len += sprintf(buf + len, "%c %d %s\r\n", g_zones[i].id, count_seats(g_zones[i].id), g_zones[i].description);
    send_all(c, buf, len);
    return 0;
}

seat_state_t seat_state(int seat, int date, int h1, int h2)
{
    if (g_seats[seat].locked)
        return S_LOCKED;

    /* Hai khoảng giờ trùng nhau khi cái này bắt đầu trước lúc cái kia kết thúc. */
    for (int i = 0; i < g_nbookings; i++) {
        booking_t *b = &g_bookings[i];
        if (b->seat == seat && b->date == date && b->h1 < h2 && h1 < b->h2)
            return S_BOOKED;
    }
    for (int i = 0; i < g_nholds; i++) {
        hold_t *h = &g_holds[i];
        if (h->seat == seat && h->date == date && h->h1 < h2 && h1 < h->h2)
            return S_HELD;
    }
    return S_FREE;
}

int find_seat(const char *id)
{
    for (int i = 0; i < g_nseats; i++)
        if (strcmp(g_seats[i].id, id) == 0)
            return i;
    return -1;
}

int zone_exists(const char *s)
{
    if (strlen(s) != 1)
        return 0;
    for (int i = 0; i < g_nzones; i++)
        if (g_zones[i].id == s[0])
            return 1;
    return 0;
}

/* Đọc ngày và khung giờ để xem chỗ, trả về 0 nếu không hợp lệ. */
static int read_view_slot(char *argv[], int *date, int *h1, int *h2)
{
    *date = parse_date(argv[0]);
    return parse_hours(argv[1], h1, h2) && slot_viewable(*date, *h1, *h2, time(NULL));
}

/* SEATS <khu> <ngày> <HH-HH> */
int cmd_seats(client_t *c, int argc, char *argv[])
{
    (void)argc;
    int date, h1, h2;
    if (!zone_exists(argv[0])) {
        send_line(c, "300 SEAT_NOT_FOUND");
        return 0;
    }
    if (!read_view_slot(argv + 1, &date, &h1, &h2)) {
        send_line(c, "305 INVALID_TIME");
        return 0;
    }

    /* Ghép cả phản hồi vào buf rồi gửi một lần. */
    char buf[REPLY_SIZE];
    int len = sprintf(buf, "111 %d\r\n", count_seats(argv[0][0]));
    for (int i = 0; i < g_nseats; i++)
        if (g_seats[i].zone == argv[0][0])
            len += sprintf(buf + len, "%s %s\r\n", g_seats[i].id, STATE_NAMES[seat_state(i, date, h1, h2)]);
    send_all(c, buf, len);
    return 0;
}

/* SEARCH <khu|*> <ngày> <HH-HH> */
int cmd_search(client_t *c, int argc, char *argv[])
{
    (void)argc;
    int date, h1, h2;
    int all = strcmp(argv[0], "*") == 0;
    if (!all && !zone_exists(argv[0])) {
        send_line(c, "300 SEAT_NOT_FOUND");
        return 0;
    }
    if (!read_view_slot(argv + 1, &date, &h1, &h2)) {
        send_line(c, "305 INVALID_TIME");
        return 0;
    }

    /* Phải biết số chỗ trống trước vì dòng đầu là số dòng. */
    int found[MAX_SEATS];
    int n = 0;
    for (int i = 0; i < g_nseats; i++)
        if ((all || g_seats[i].zone == argv[0][0]) && seat_state(i, date, h1, h2) == S_FREE)
            found[n++] = i;

    char buf[REPLY_SIZE];
    int len = sprintf(buf, "112 %d\r\n", n);
    for (int i = 0; i < n; i++)
        len += sprintf(buf + len, "%s\r\n", g_seats[found[i]].id);
    send_all(c, buf, len);
    return 0;
}
