/*
 * net.h - Quản lý kết nối client: luồng cho mỗi client, gửi dòng.
 */
#ifndef NET_H
#define NET_H

#include "types.h"

/* Tạo client_t cho socket vừa accept và chạy luồng riêng cho nó.
 * Nếu đã đủ MAX_CLIENTS thì gửi 500 SERVER_BUSY rồi đóng kết nối. */
void net_start_client(int fd, const struct sockaddr_in *addr);

/* Báo 690 KICKED SHUTDOWN cho mọi client trước khi tắt server.
 * Hàm giữ luôn g_lock, không nhả: sau đó chương trình phải kết thúc. */
void net_shutdown(void);

/* Tìm phiên đang đăng nhập bằng tài khoản uid, NULL nếu không có.
 * Phải gọi khi đang giữ g_lock. */
client_t *net_find_user(int uid);

/* Gửi line cho mọi client đang WATCH (zone, date). Phải gọi khi đang giữ g_lock. */
void net_send_watchers(char zone, int date, const char *line);

/* Gửi hết len byte. Phải gọi khi đang giữ g_lock. Trả về 0, hoặc -1 nếu lỗi. */
int send_all(client_t *c, const char *buf, int len);

/* Gửi một dòng (kiểu printf) tới client, tự thêm "\r\n".
 * Phải gọi khi đang giữ g_lock. Trả về 0 nếu gửi hết, -1 nếu lỗi. */
int send_line(client_t *c, const char *fmt, ...);

#endif /* NET_H */
