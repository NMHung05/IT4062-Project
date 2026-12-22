/*
 * waitlist.h - Danh sách chờ: WAIT, UNWAIT, MYWAITS.
 */
#ifndef WAITLIST_H
#define WAITLIST_H

#include "types.h"

#include <time.h>

/* Xóa các mục chờ có khung giờ đã bắt đầu. Luồng hẹn giờ gọi khi đang giữ g_lock. */
void expire_waits(time_t now);

int cmd_wait(client_t *c, int argc, char *argv[]);
int cmd_unwait(client_t *c, int argc, char *argv[]);
int cmd_mywaits(client_t *c, int argc, char *argv[]);

#endif /* WAITLIST_H */
