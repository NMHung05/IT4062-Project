#include "waitlist.h"
#include "booking.h"
#include "net.h"
#include "seat.h"
#include "timeslot.h"
#include "watch.h"

#include <stdio.h>

static int g_next_wait_id = 1;

/* Xóa phần tử i, dời các phần tử sau lên để giữ thứ tự đăng ký. */
static void remove_wait(int i)
{
    for (int j = i; j < g_nwaits - 1; j++)
        g_waits[j] = g_waits[j + 1];
    g_nwaits--;
}

void remove_wait_id(int id)
{
    for (int i = 0; i < g_nwaits; i++)
        if (g_waits[i].id == id) {
            remove_wait(i);
            return;
        }
}

/* Vị trí của mục i: số mục cùng đích, cùng ngày, giờ giao nhau, tính từ đầu hàng tới i. */
static int wait_position(int i)
{
    wait_t *w = &g_waits[i];
    int pos = 0;
    for (int j = 0; j <= i; j++) {
        wait_t *o = &g_waits[j];
        if (o->seat == w->seat && o->zone == w->zone && o->date == w->date
            && o->h1 < w->h2 && w->h1 < o->h2)
            pos++;
    }
    return pos;
}

/* 1 nếu đích đang trống trọn khung giờ: ghế đó trống, hoặc khu có ít nhất một ghế trống. */
static int target_free(int seat, char zone, int date, int h1, int h2)
{
    if (seat != -1)
        return seat_state(seat, date, h1, h2) == S_FREE;
    for (int i = 0; i < g_nseats; i++)
        if (g_seats[i].zone == zone && seat_state(i, date, h1, h2) == S_FREE)
            return 1;
    return 0;
}

static int has_same_wait(int uid, int seat, char zone, int date, int h1, int h2)
{
    for (int i = 0; i < g_nwaits; i++) {
        wait_t *w = &g_waits[i];
        if (w->uid == uid && w->seat == seat && w->zone == zone
            && w->date == date && w->h1 == h1 && w->h2 == h2)
            return 1;
    }
    return 0;
}

/* 1 nếu mục chờ w nhận được ghế seat ngay lúc này. */
static int can_serve(wait_t *w, int seat)
{
    if (w->seat != seat && !(w->seat == -1 && w->zone == g_seats[seat].zone))
        return 0;
    return seat_state(seat, w->date, w->h1, w->h2) == S_FREE
        && slot_bookable(w->date, w->h1, w->h2, time(NULL))
        && net_find_user(w->uid) != NULL
        && find_hold_of(w->uid) == -1
        && !has_overlap_booking(w->uid, w->date, w->h1, w->h2);
}

void seat_freed(int seat, int date, int h1, int h2)
{
    char d[16];
    format_date(date, d);

    /* Vùng trống dài tối đa MAX_HOURS giờ nên có tối đa ngần ấy người nhận. */
    wait_t served[MAX_HOURS];
    int n = 0;
    for (int i = 0; i < g_nwaits && g_nholds < MAX_HOLDS; i++) {
        wait_t *w = &g_waits[i];
        if (w->date != date || w->h1 >= h2 || h1 >= w->h2 || !can_serve(w, seat))
            continue;
        int id = add_hold(w->uid, seat, date, w->h1, w->h2, w->id);
        char line[128];
        snprintf(line, sizeof(line), "620 WAIT_READY W%d H%d %s %s %02d-%02d %d",
                 w->id, id, g_seats[seat].id, d, w->h1, w->h2, HOLD_SECONDS);
        send_line(net_find_user(w->uid), line);
        served[n++] = *w;
    }

    /* Chuyển trọn khung giờ cho người khác: ghế vẫn HELD nên không báo gì. */
    if (n == 1 && served[0].h1 == h1 && served[0].h2 == h2)
        return;
    notify_seat(seat, date, h1, h2, "FREE");
    for (int i = 0; i < n; i++)
        notify_seat(seat, date, served[i].h1, served[i].h2, "HELD");
}

void expire_waits(time_t now)
{
    int i = 0;
    while (i < g_nwaits) {
        wait_t *w = &g_waits[i];
        if (!slot_bookable(w->date, w->h1, w->h2, now))
            remove_wait(i); /* phần tử sau đã dời lên chỗ i, nên không tăng i */
        else
            i++;
    }
}

/* WAIT <chỗ|khu> <ngày> <HH-HH> */
int cmd_wait(client_t *c, int argc, char *argv[])
{
    (void)argc;
    int seat = -1;
    char zone;
    if (zone_exists(argv[0])) {
        zone = argv[0][0];
    } else if ((seat = find_seat(argv[0])) != -1) {
        zone = g_seats[seat].zone;
    } else {
        send_line(c, "300 SEAT_NOT_FOUND");
        return 0;
    }

    int date = parse_date(argv[1]);
    int h1, h2;
    if (!parse_hours(argv[2], &h1, &h2) || !slot_bookable(date, h1, h2, time(NULL)))
        send_line(c, "305 INVALID_TIME");
    else if (has_overlap_booking(c->uid, date, h1, h2))
        send_line(c, "307 OVERLAP");
    else if (has_same_wait(c->uid, seat, zone, date, h1, h2))
        send_line(c, "308 ALREADY_WAITING");
    else if (target_free(seat, zone, date, h1, h2))
        send_line(c, "309 SEAT_AVAILABLE");
    else if (g_nwaits == MAX_WAITS)
        send_line(c, "999 UNKNOWN_ERROR");
    else {
        wait_t w = { g_next_wait_id++, c->uid, seat, zone, date, h1, h2 };
        g_waits[g_nwaits++] = w;
        char line[64];
        snprintf(line, sizeof(line), "140 W%d %d", w.id, wait_position(g_nwaits - 1));
        send_line(c, line);
    }
    return 0;
}

/* UNWAIT <wait_id> */
int cmd_unwait(client_t *c, int argc, char *argv[])
{
    (void)argc;
    int id = parse_id(argv[0], 'W');
    for (int i = 0; i < g_nwaits; i++)
        if (g_waits[i].id == id && g_waits[i].uid == c->uid) {
            remove_wait(i);
            send_line(c, "100 OK");
            return 0;
        }
    send_line(c, "311 WAIT_NOT_FOUND");
    return 0;
}

/* MYWAITS */
int cmd_mywaits(client_t *c, int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    int n = 0;
    for (int i = 0; i < g_nwaits; i++)
        if (g_waits[i].uid == c->uid)
            n++;

    /* Mỗi dòng dưới 48 byte. Mảng lớn nên để static; chỉ dùng khi giữ g_lock nên an toàn. */
    static char buf[MAX_WAITS * 48 + 16];
    char d[16], target[8];
    int len = sprintf(buf, "141 %d\r\n", n);
    for (int i = 0; i < g_nwaits; i++) {
        wait_t *w = &g_waits[i];
        if (w->uid != c->uid)
            continue;
        if (w->seat != -1)
            sprintf(target, "%s", g_seats[w->seat].id);
        else
            sprintf(target, "%c", w->zone);
        format_date(w->date, d);
        len += sprintf(buf + len, "W%d %s %s %02d-%02d %d\r\n", w->id, target, d, w->h1, w->h2,
                       wait_position(i));
    }
    send_all(c, buf, len);
    return 0;
}
