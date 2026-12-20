/*
 * seat.h - Danh sách khu, ghế trong RAM và các lệnh xem chỗ.
 */
#ifndef SEAT_H
#define SEAT_H

#include "types.h"

#define MAX_ZONES 26
#define MAX_SEATS 200

typedef struct {
    char id; /* 'A' */
    char description[64];
} zone_t;

typedef struct {
    char id[8]; /* "A05" */
    char zone;
    int locked;
} seat_t;

/* Chỉ dùng khi đang giữ g_lock. */
extern zone_t g_zones[MAX_ZONES];
extern int g_nzones;
extern seat_t g_seats[MAX_SEATS];
extern int g_nseats;

int cmd_zones(client_t *c, int argc, char *argv[]);

#endif /* SEAT_H */
