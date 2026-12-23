/*
 * session.h - Phiên đăng nhập trên web. Mỗi phiên giữ một kết nối TCP
 * tới server đặt chỗ, và được nhận ra bằng cookie.
 */
#ifndef SESSION_H
#define SESSION_H

#define COOKIE_LEN 33 /* 32 ký tự hex và '\0' */

/* Địa chỉ server đặt chỗ. */
void session_init(const char *ip, int port);

/* Các hàm dưới trả về mã phản hồi của server, 0 nếu không kết nối được. */

int session_register(const char *user, const char *pass, const char *name);

/* Trả về 100 và ghi cookie nếu đăng nhập thành công. */
int session_login(const char *user, const char *pass, char *cookie);

/* Gửi lệnh của phiên cookie. reply nhận mọi dòng phản hồi, cách nhau bằng '\n'.
 * Trả về 0 nếu phiên không còn. */
int session_request(const char *cookie, const char *cmd, char *reply, int size);

void session_logout(const char *cookie);

#endif /* SESSION_H */
