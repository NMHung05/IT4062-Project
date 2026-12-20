#include "seat.h"
#include "net.h"

zone_t g_zones[MAX_ZONES];
int g_nzones = 0;
seat_t g_seats[MAX_SEATS];
int g_nseats = 0;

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
    send_line(c, "110 %d", g_nzones);
    for (int i = 0; i < g_nzones; i++)
        send_line(c, "%c %d %s", g_zones[i].id, count_seats(g_zones[i].id), g_zones[i].description);
    return 0;
}
