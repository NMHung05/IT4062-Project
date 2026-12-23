/*
 * page.h - Sinh HTML cho các trang web.
 */
#ifndef PAGE_H
#define PAGE_H

#include "timeslot.h"

/* Khu, ngày, khung giờ đang xem, ví dụ "A", "2026-12-01", "08", "10". */
typedef struct {
    char zone[2];
    char date[11];
    char from[3];
    char to[3];
} view_t;

/* Nối str vào cuối *output, tự cấp phát thêm bộ nhớ. Dùng xong phải free. */
void append(char **output, const char *str);

/* Như append nhưng đổi < > & " thành mã HTML. Dùng cho dữ liệu người dùng nhập. */
void append_escaped(char **output, const char *str);

/* Trang "/": form đăng nhập và form đăng ký, msg là thông báo (rỗng nếu không có). */
void page_login(char **out, const char *msg);

/* Trang "/seats". profile, zones, seats là phản hồi của lệnh PROFILE, ZONES, SEATS,
 * days là các ngày chọn được. seats rỗng thì chỉ hiện msg. */
void page_seats(char **out, const char *profile, const view_t *v, char days[][11],
                const char *zones, const char *seats, const char *msg);

#endif /* PAGE_H */
