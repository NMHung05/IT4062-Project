/*
 * waitlist.h - Danh sách chờ: WAIT, UNWAIT, MYWAITS.
 */
#ifndef WAITLIST_H
#define WAITLIST_H

#include "types.h"

#include <time.h>

/* Gọi khi ghế seat vừa trống khung h1-h2: giữ hộ cho người chờ đủ điều kiện
 * và gửi 620, hoặc báo 600 FREE nếu không ai nhận. Gọi khi đang giữ g_lock. */
void seat_freed(int seat, int date, int h1, int h2);

/* Xóa mục chờ theo mã, bỏ qua nếu không có. */
void remove_wait_id(int id);

/* Xóa các mục chờ có khung giờ đã bắt đầu. Luồng hẹn giờ gọi khi đang giữ g_lock. */
void expire_waits(time_t now);

int cmd_wait(client_t *c, int argc, char *argv[]);
int cmd_unwait(client_t *c, int argc, char *argv[]);
int cmd_mywaits(client_t *c, int argc, char *argv[]);

#endif /* WAITLIST_H */
