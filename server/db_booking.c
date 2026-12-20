#include "db_booking.h"
#include "db.h"
#include "seat.h"

#include <stdio.h>
#include <string.h>

static int load_zones(void)
{
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(g_db, "SELECT id, description FROM zones ORDER BY id", -1, &st, NULL) != SQLITE_OK)
        return -1;

    g_nzones = 0;
    int ret;
    while ((ret = sqlite3_step(st)) == SQLITE_ROW && g_nzones < MAX_ZONES) {
        zone_t *z = &g_zones[g_nzones++];
        z->id = sqlite3_column_text(st, 0)[0];
        snprintf(z->description, sizeof(z->description), "%s", (const char *)sqlite3_column_text(st, 1));
    }
    sqlite3_finalize(st);
    return ret == SQLITE_DONE ? 0 : -1;
}

static int load_seats(void)
{
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(g_db, "SELECT id, zone, status FROM seats ORDER BY id", -1, &st, NULL) != SQLITE_OK)
        return -1;

    g_nseats = 0;
    int ret;
    while ((ret = sqlite3_step(st)) == SQLITE_ROW && g_nseats < MAX_SEATS) {
        seat_t *s = &g_seats[g_nseats++];
        snprintf(s->id, sizeof(s->id), "%s", (const char *)sqlite3_column_text(st, 0));
        s->zone = sqlite3_column_text(st, 1)[0];
        s->locked = strcmp((const char *)sqlite3_column_text(st, 2), "LOCKED") == 0;
    }
    sqlite3_finalize(st);
    return ret == SQLITE_DONE ? 0 : -1;
}

int db_load_seats(void)
{
    if (load_zones() == -1 || load_seats() == -1) {
        printf("Không nạp được danh sách ghế: %s\n", sqlite3_errmsg(g_db));
        return -1;
    }
    return 0;
}
