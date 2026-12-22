/*
 * conn.h - Tầng mạng của client: kết nối, gửi lệnh, tách dòng nhận được.
 */
#ifndef CONN_H
#define CONN_H

#include "protocol.h"

#include <stdio.h>

/* Bộ đệm giữ dòng đang nhận dở. Khởi tạo len = 0. */
typedef struct {
    char line[PROTO_MAX_LINE];
    int len;
} conn_t;

/* Kết nối tới server. Trả về socket, hoặc -1 nếu lỗi. */
int conn_open(const char *ip, int port);

/* Gửi một lệnh, tự thay '\n' cuối dòng bằng "\r\n". Trả về 0, hoặc -1 nếu lỗi. */
int conn_send(int sock, const char *cmd);

/* Nhận n byte vừa recv, in ra out các dòng đã trọn vẹn. */
void conn_feed(conn_t *st, const char *data, int n, FILE *out);

#endif /* CONN_H */
