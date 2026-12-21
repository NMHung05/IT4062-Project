#include "watch.h"
#include "net.h"
#include "seat.h"
#include "timeslot.h"

#include <stdio.h>

void notify_seat(int seat, int date, int h1, int h2, const char *state)
{
    char line[64], d[16];
    format_date(date, d);
    sprintf(line, "600 SEAT %s %s %02d-%02d %s", g_seats[seat].id, d, h1, h2, state);
    net_send_watchers(g_seats[seat].zone, date, line);
}

static int find_watch(client_t *c, char zone, int date)
{
    for (int i = 0; i < c->nwatch; i++)
        if (c->watch[i].zone == zone && c->watch[i].date == date)
            return i;
    return -1;
}

/* WATCH <khu> <ngày> */
int cmd_watch(client_t *c, int argc, char *argv[])
{
    (void)argc;
    int date = parse_date(argv[1]);
    if (!zone_exists(argv[0]))
        send_line(c, "300 SEAT_NOT_FOUND");
    else if (date == 0 || !date_in_range(date, time(NULL)))
        send_line(c, "305 INVALID_TIME");
    else if (find_watch(c, argv[0][0], date) != -1)
        send_line(c, "100 OK"); /* đã theo dõi rồi */
    else if (c->nwatch == MAX_WATCH)
        send_line(c, "310 WATCH_LIMIT");
    else {
        watch_t w = { argv[0][0], date };
        c->watch[c->nwatch++] = w;
        send_line(c, "100 OK");
    }
    return 0;
}

/* UNWATCH <khu> <ngày>: bỏ theo dõi nếu có, luôn trả 100. */
int cmd_unwatch(client_t *c, int argc, char *argv[])
{
    (void)argc;
    int i = find_watch(c, argv[0][0], parse_date(argv[1]));
    if (i != -1)
        c->watch[i] = c->watch[--c->nwatch];
    send_line(c, "100 OK");
    return 0;
}
