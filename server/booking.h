/*
 * booking.h - Giữ chỗ và đặt chỗ.
 */
#ifndef BOOKING_H
#define BOOKING_H

#include "types.h"

#define HOLD_SECONDS 60
#define HOLD_WARN 10 /* gửi 611 khi còn 10 giây */

/* Đọc mã dạng "H12" với prefix 'H', trả về 0 nếu sai định dạng. */
int parse_id(const char *s, char prefix);

/* Vị trí lượt giữ của uid trong g_holds, -1 nếu không giữ chỗ nào. */
int find_hold_of(int uid);

/* Thêm lượt giữ 60 giây, trả về mã. Người gọi phải kiểm tra điều kiện trước. */
int add_hold(int uid, int seat, int date, int h1, int h2, int wait_id);

/* Bỏ lượt giữ của uid (khi LOGOUT hoặc mất kết nối). Gọi khi đang giữ g_lock. */
void release_holds_of(int uid);

/* Gửi 611 cho lượt sắp hết hạn, xóa và gửi 610 cho lượt đã hết hạn.
 * Luồng hẹn giờ gọi mỗi giây, khi đang giữ g_lock. */
void expire_holds(time_t now);

/* 1 nếu uid đã đặt một chỗ khác trùng khung giờ. */
int has_overlap_booking(int uid, int date, int h1, int h2);

int cmd_hold(client_t *c, int argc, char *argv[]);
int cmd_confirm(client_t *c, int argc, char *argv[]);
int cmd_mybookings(client_t *c, int argc, char *argv[]);
int cmd_cancel(client_t *c, int argc, char *argv[]);
int cmd_history(client_t *c, int argc, char *argv[]);
int cmd_release(client_t *c, int argc, char *argv[]);

#endif /* BOOKING_H */
