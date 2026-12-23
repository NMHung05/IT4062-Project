/*
 * page.h - Sinh HTML cho các trang web.
 */
#ifndef PAGE_H
#define PAGE_H

/* Nối str vào cuối *output, tự cấp phát thêm bộ nhớ. Dùng xong phải free. */
void append(char **output, const char *str);

/* Trang "/": form đăng nhập và form đăng ký. */
void page_login(char **out);

#endif /* PAGE_H */
