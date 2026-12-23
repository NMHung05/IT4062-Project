/*
 * page.h - Sinh HTML cho các trang web.
 */
#ifndef PAGE_H
#define PAGE_H

/* Nối str vào cuối *output, tự cấp phát thêm bộ nhớ. Dùng xong phải free. */
void append(char **output, const char *str);

/* Như append nhưng đổi < > & " thành mã HTML. Dùng cho dữ liệu người dùng nhập. */
void append_escaped(char **output, const char *str);

/* Trang "/": form đăng nhập và form đăng ký, msg là thông báo (rỗng nếu không có). */
void page_login(char **out, const char *msg);

/* Trang "/seats". */
void page_seats(char **out, const char *fullname);

#endif /* PAGE_H */
