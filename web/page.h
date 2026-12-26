/*
 * page.h - Sinh HTML cho các trang web.
 */
#ifndef PAGE_H
#define PAGE_H

#include "session.h"
#include "timeslot.h"

/* Nối str vào cuối *output, tự cấp phát thêm bộ nhớ. Dùng xong phải free. */
void append(char **output, const char *str);

/* Như append nhưng đổi < > & " thành mã HTML. Dùng cho dữ liệu người dùng nhập. */
void append_escaped(char **output, const char *str);

/* Trang "/": form đăng nhập và form đăng ký, msg là thông báo (rỗng nếu không có). */
void page_login(char **out, const char *msg);

/* Trang "/seats". profile, zones, seats là phản hồi của lệnh PROFILE, ZONES, SEATS,
 * days là các ngày chọn được, hold là chỗ đang giữ. seats rỗng thì chỉ hiện msg.
 * refresh khác 0 thì trang tự tải lại. */
void page_seats(char **out, const char *profile, const view_t *v, char days[][11], const char *zones,
                const char *seats, const web_hold_t *hold, int refresh, const char *msg);

/* Trang "/bookings": lượt đặt sắp tới, danh sách chờ và lịch sử, lần lượt là
 * phản hồi của MYBOOKINGS, MYWAITS, HISTORY. */
void page_bookings(char **out, const char *profile, const char *bookings, const char *waits,
                   const char *history, const web_hold_t *hold, const char *msg);

/* Trang "/account": đổi họ tên, đổi mật khẩu. */
void page_account(char **out, const char *profile, const char *msg);

#endif /* PAGE_H */
