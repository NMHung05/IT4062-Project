/*
 * seat.h - Danh sách khu, ghế trong RAM và các lệnh xem chỗ.
 */
#ifndef SEAT_H
#define SEAT_H

#include "protocol.h"
#include "types.h"

#include <time.h>

#define MAX_ZONES 26
#define MAX_SEATS 200
#define MAX_HOLDS MAX_CLIENTS /* mỗi người giữ tối đa một chỗ */
#define MAX_BOOKINGS 20000    /* 200 ghế x 14 giờ x 7 ngày */
#define MAX_WAITS 1000

typedef enum
{
    S_FREE,
    S_HELD,
    S_BOOKED,
    S_LOCKED
} seat_state_t;

typedef struct
{
    char id; /* 'A' */
    char description[64];
} zone_t;

typedef struct
{
    char id[8]; /* "A05" */
    char zone;
    int locked;
} seat_t;

/* Trong hai cấu trúc dưới, seat là vị trí trong g_seats, date dạng YYYYMMDD. */
typedef struct
{
    int id; /* bookings.id trong DB */
    int uid, seat, date, h1, h2;
} booking_t;

typedef struct
{
    int id;
    int uid, seat, date, h1, h2;
    time_t expire;
    int warned;
    int wait_id; 
} hold_t;

typedef struct {
    int id, uid;
    int seat;  /* vị trí ghế, hoặc -1 nếu chờ bất kỳ chỗ nào trong khu */
    char zone;
    int date, h1, h2;
} wait_t;

/* Chỉ dùng khi đang giữ g_lock. */
extern zone_t g_zones[MAX_ZONES];
extern int g_nzones;
extern seat_t g_seats[MAX_SEATS];
extern int g_nseats;
extern booking_t g_bookings[MAX_BOOKINGS]; /* các lượt đặt còn hiệu lực */
extern int g_nbookings;
extern wait_t g_waits[MAX_WAITS]; /* xếp theo thứ tự đăng ký */
extern int g_nwaits;
extern hold_t g_holds[MAX_HOLDS];
extern int g_nholds;

/* Trạng thái của một ghế trong khoảng giờ h1-h2. */
seat_state_t seat_state(int seat, int date, int h1, int h2);

int cmd_zones(client_t *c, int argc, char *argv[]);
int cmd_seats(client_t *c, int argc, char *argv[]);
int cmd_search(client_t *c, int argc, char *argv[]);

/* Vị trí ghế trong g_seats theo mã, ví dụ "A05"; -1 nếu không có. */
int find_seat(const char *id);

/* 1 nếu s là mã một khu đang có, ví dụ "A". */
int zone_exists(const char *s);

#endif /* SEAT_H */
