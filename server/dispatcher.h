/*
 * dispatcher.h - Phân tích một dòng lệnh và gọi hàm xử lý tương ứng.
 */
#ifndef DISPATCHER_H
#define DISPATCHER_H

#include "types.h"

/* Xử lý một dòng lệnh của client (đã bỏ "\r\n").
 * Trả về 1 nếu cần đóng kết nối (QUIT), 0 nếu tiếp tục. */
int dispatch(client_t *c, char *line);

#endif /* DISPATCHER_H */
