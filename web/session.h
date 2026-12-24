/*
 * session.h - Phiên đăng nhập trên web. Mỗi phiên giữ một kết nối TCP
 * tới server đặt chỗ, và được nhận ra bằng cookie.
 */
#ifndef SESSION_H
#define SESSION_H

#include <time.h>

#define COOKIE_LEN 33 /* 32 ký tự hex và '\0' */

/* Khu, ngày, khung giờ đang xem, ví dụ "A", "2026-12-01", "08", "10". */
typedef struct {
    char zone[2];
    char date[11];
    char from[3];
    char to[3];
} view_t;

/* Chỗ mà phiên đang giữ, id rỗng nếu không giữ chỗ nào. */
typedef struct {
    char id[16]; /* mã server trả về, ví dụ H12 */
    char seat[8];
    view_t view;
    time_t expire;
} web_hold_t;

/* Địa chỉ server đặt chỗ. */
void session_init(const char *ip, int port);

/* Các hàm dưới trả về mã phản hồi của server, 0 nếu không kết nối được. */

int session_register(const char *user, const char *pass, const char *name);

/* Trả về 100 và ghi cookie nếu đăng nhập thành công. */
int session_login(const char *user, const char *pass, char *cookie);

/* Gửi lệnh của phiên cookie. reply nhận mọi dòng phản hồi, cách nhau bằng '\n'.
 * Trả về 0 nếu phiên không còn. */
int session_request(const char *cookie, const char *cmd, char *reply, int size);

/* Ghi nhớ chỗ vừa giữ. */
void session_set_hold(const char *cookie, const web_hold_t *hold);

/* Lấy chỗ đang giữ vào *hold. Trả về 1 nếu đang giữ, 0 nếu không,
 * -1 nếu vừa hết hạn (chỉ báo một lần). */
int session_get_hold(const char *cookie, web_hold_t *hold);

void session_logout(const char *cookie);

#endif /* SESSION_H */
