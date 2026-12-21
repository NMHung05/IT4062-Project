#include "db_booking.h"
#include "db.h"
#include "seat.h"
#include "timeslot.h"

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

/* Tìm vị trí ghế trong g_seats theo mã, -1 nếu không có. */
static int seat_index(const char *id)
{
    for (int i = 0; i < g_nseats; i++)
        if (strcmp(g_seats[i].id, id) == 0)
            return i;
    return -1;
}

int db_load_bookings(void)
{
    const char *sql = "SELECT id, user_id, seat_id, date, start_hour, end_hour FROM bookings "
                      "WHERE status = 'BOOKED' AND date >= date('now', 'localtime')";
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(g_db, sql, -1, &st, NULL) != SQLITE_OK) {
        printf("Không nạp được lượt đặt: %s\n", sqlite3_errmsg(g_db));
        return -1;
    }

    g_nbookings = 0;
    int ret;
    while ((ret = sqlite3_step(st)) == SQLITE_ROW && g_nbookings < MAX_BOOKINGS) {
        booking_t *b = &g_bookings[g_nbookings];
        b->id = sqlite3_column_int(st, 0);
        b->uid = sqlite3_column_int(st, 1);
        b->seat = seat_index((const char *)sqlite3_column_text(st, 2));
        b->date = parse_date((const char *)sqlite3_column_text(st, 3));
        b->h1 = sqlite3_column_int(st, 4);
        b->h2 = sqlite3_column_int(st, 5);
        if (b->seat != -1 && b->date != 0)
            g_nbookings++;
    }
    sqlite3_finalize(st);
    return ret == SQLITE_DONE ? 0 : -1;
}

static int insert_booking_row(int uid, const char *seat_id, const char *date, int h1, int h2)
{
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(g_db, "INSERT INTO bookings (user_id, seat_id, date, start_hour, end_hour) "
                                 "VALUES (?, ?, ?, ?, ?)", -1, &st, NULL) != SQLITE_OK)
        return -1;
    sqlite3_bind_int(st, 1, uid);
    sqlite3_bind_text(st, 2, seat_id, -1, SQLITE_STATIC);
    sqlite3_bind_text(st, 3, date, -1, SQLITE_STATIC);
    sqlite3_bind_int(st, 4, h1);
    sqlite3_bind_int(st, 5, h2);
    int ret = sqlite3_step(st);
    sqlite3_finalize(st);
    return ret == SQLITE_DONE ? 0 : -1;
}

static int insert_slot_row(int bid, const char *seat_id, const char *date, int hour)
{
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(g_db, "INSERT INTO booking_slots (booking_id, seat_id, date, hour) "
                                 "VALUES (?, ?, ?, ?)", -1, &st, NULL) != SQLITE_OK)
        return -1;
    sqlite3_bind_int(st, 1, bid);
    sqlite3_bind_text(st, 2, seat_id, -1, SQLITE_STATIC);
    sqlite3_bind_text(st, 3, date, -1, SQLITE_STATIC);
    sqlite3_bind_int(st, 4, hour);
    int ret = sqlite3_step(st);
    sqlite3_finalize(st);
    return ret == SQLITE_DONE ? 0 : -1;
}

int db_insert_booking(int uid, const char *seat_id, int date, int h1, int h2)
{
    char d[16];
    format_date(date, d);

    if (sqlite3_exec(g_db, "BEGIN", NULL, NULL, NULL) != SQLITE_OK)
        return -1;

    int ok = insert_booking_row(uid, seat_id, d, h1, h2) == 0;
    int id = (int)sqlite3_last_insert_rowid(g_db);

    /* Mỗi giờ một dòng; khóa chính (seat_id, date, hour) chặn đặt trùng. */
    for (int h = h1; ok && h < h2; h++)
        ok = insert_slot_row(id, seat_id, d, h) == 0;

    if (ok && sqlite3_exec(g_db, "COMMIT", NULL, NULL, NULL) == SQLITE_OK)
        return id;

    printf("ERROR: không ghi được lượt đặt: %s\n", sqlite3_errmsg(g_db));
    sqlite3_exec(g_db, "ROLLBACK", NULL, NULL, NULL);
    return -1;
}

int db_my_bookings(int uid, int today, int hour, booking_t *out, int max)
{
    const char *sql = "SELECT id, seat_id, date, start_hour, end_hour FROM bookings "
                      "WHERE user_id = ? AND status = 'BOOKED' "
                      "AND (date > ? OR (date = ? AND end_hour > ?)) "
                      "ORDER BY date, start_hour";
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(g_db, sql, -1, &st, NULL) != SQLITE_OK)
        return -1;

    char d[16];
    format_date(today, d);
    sqlite3_bind_int(st, 1, uid);
    sqlite3_bind_text(st, 2, d, -1, SQLITE_STATIC);
    sqlite3_bind_text(st, 3, d, -1, SQLITE_STATIC);
    sqlite3_bind_int(st, 4, hour);

    int n = 0, ret;
    while ((ret = sqlite3_step(st)) == SQLITE_ROW && n < max) {
        booking_t *b = &out[n];
        b->id = sqlite3_column_int(st, 0);
        b->uid = uid;
        b->seat = seat_index((const char *)sqlite3_column_text(st, 1));
        b->date = parse_date((const char *)sqlite3_column_text(st, 2));
        b->h1 = sqlite3_column_int(st, 3);
        b->h2 = sqlite3_column_int(st, 4);
        if (b->seat != -1)
            n++;
    }
    sqlite3_finalize(st);
    return (ret == SQLITE_DONE || ret == SQLITE_ROW) ? n : -1;
}

int db_cancel_booking(int bid, int uid)
{
    if (sqlite3_exec(g_db, "BEGIN", NULL, NULL, NULL) != SQLITE_OK)
        return -1;

    sqlite3_stmt *st;
    int ok = sqlite3_prepare_v2(g_db, "UPDATE bookings SET status = 'CANCELLED', "
                                      "updated_at = datetime('now', 'localtime') "
                                      "WHERE id = ? AND user_id = ? AND status = 'BOOKED'",
                                -1, &st, NULL) == SQLITE_OK;
    if (ok) {
        sqlite3_bind_int(st, 1, bid);
        sqlite3_bind_int(st, 2, uid);
        ok = sqlite3_step(st) == SQLITE_DONE && sqlite3_changes(g_db) == 1;
        sqlite3_finalize(st);
    }

    if (ok)
        ok = sqlite3_prepare_v2(g_db, "DELETE FROM booking_slots WHERE booking_id = ?", -1, &st, NULL) == SQLITE_OK;
    if (ok) {
        sqlite3_bind_int(st, 1, bid);
        ok = sqlite3_step(st) == SQLITE_DONE;
        sqlite3_finalize(st);
    }

    if (ok && sqlite3_exec(g_db, "COMMIT", NULL, NULL, NULL) == SQLITE_OK)
        return 0;

    printf("ERROR: không hủy được lượt đặt B%d: %s\n", bid, sqlite3_errmsg(g_db));
    sqlite3_exec(g_db, "ROLLBACK", NULL, NULL, NULL);
    return -1;
}

int db_history(int uid, int today, int hour, history_t *out, int max)
{
    const char *sql = "SELECT id, seat_id, date, start_hour, end_hour, status FROM bookings "
                      "WHERE user_id = ? "
                      "AND NOT (status = 'BOOKED' AND (date > ? OR (date = ? AND end_hour > ?))) "
                      "ORDER BY date DESC, start_hour DESC LIMIT ?";
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(g_db, sql, -1, &st, NULL) != SQLITE_OK)
        return -1;

    char d[16];
    format_date(today, d);
    sqlite3_bind_int(st, 1, uid);
    sqlite3_bind_text(st, 2, d, -1, SQLITE_STATIC);
    sqlite3_bind_text(st, 3, d, -1, SQLITE_STATIC);
    sqlite3_bind_int(st, 4, hour);
    sqlite3_bind_int(st, 5, max);

    int n = 0, ret;
    while ((ret = sqlite3_step(st)) == SQLITE_ROW) {
        booking_t *b = &out[n].b;
        b->id = sqlite3_column_int(st, 0);
        b->uid = uid;
        b->seat = seat_index((const char *)sqlite3_column_text(st, 1));
        b->date = parse_date((const char *)sqlite3_column_text(st, 2));
        b->h1 = sqlite3_column_int(st, 3);
        b->h2 = sqlite3_column_int(st, 4);
        /* Lượt BOOKED đã qua giờ kết thúc được coi là DONE. */
        out[n].cancelled = strcmp((const char *)sqlite3_column_text(st, 5), "CANCELLED") == 0;
        if (b->seat != -1)
            n++;
    }
    sqlite3_finalize(st);
    return ret == SQLITE_DONE ? n : -1;
}
