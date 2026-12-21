/*
 * watch.h - Theo dõi khu và ngày, phát sự kiện 600 khi chỗ đổi trạng thái.
 */
#ifndef WATCH_H
#define WATCH_H

#include "types.h"

/* Gửi "600 SEAT <chỗ> <ngày> <HH-HH> <state>" cho người đang WATCH khu và ngày đó.
 * Phải gọi khi đang giữ g_lock. */
void notify_seat(int seat, int date, int h1, int h2, const char *state);

int cmd_watch(client_t *c, int argc, char *argv[]);
int cmd_unwatch(client_t *c, int argc, char *argv[]);

#endif /* WATCH_H */
