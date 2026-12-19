/*
 * protocol.h - Hằng số giao thức dùng chung giữa server và client.
 * Đặc tả đầy đủ: docs/de-cuong.md mục 4.
 */
#ifndef PROTOCOL_H
#define PROTOCOL_H

#define DEFAULT_PORT   5500
#define MAX_CLIENTS    100

/* Độ dài tối đa của một dòng, tính cả "\r\n". Cũng là cỡ bộ đệm recv. */
#define PROTO_MAX_LINE 1024

#endif /* PROTOCOL_H */
