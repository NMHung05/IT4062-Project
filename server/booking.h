/*
 * booking.h - Giữ chỗ và đặt chỗ.
 */
#ifndef BOOKING_H
#define BOOKING_H

#include "types.h"

#define HOLD_SECONDS 60

/* Đọc mã dạng "H12" với prefix 'H', trả về 0 nếu sai định dạng. */
int parse_id(const char *s, char prefix);

/* Bỏ lượt giữ của uid (khi LOGOUT hoặc mất kết nối). Gọi khi đang giữ g_lock. */
void release_holds_of(int uid);

int cmd_hold(client_t *c, int argc, char *argv[]);
int cmd_release(client_t *c, int argc, char *argv[]);

#endif /* BOOKING_H */
