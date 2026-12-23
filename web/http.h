/*
 * http.h - Đọc request HTTP và lấy dữ liệu trong đó.
 */
#ifndef HTTP_H
#define HTTP_H

/* Đọc trọn một request (header và body) vào buf. Trả về 0, hoặc -1 nếu lỗi. */
int read_request(int client, char *buf, int size);

/* Lấy cookie "sid" của request vào out (rỗng nếu không có). */
void get_cookie(const char *req, char *out, int size);

/* Lấy giá trị của name trong chuỗi dạng user=an&pass=123456 (body hoặc phần sau
 * dấu ? của URL). Kết quả như form_value. */
int param_value(const char *params, const char *name, char *out, int size);

/* Lấy trường name trong form gửi lên. Trả về độ dài,
 * hoặc -1 nếu không có, quá dài hay chứa ký tự điều khiển. */
int form_value(const char *req, const char *name, char *out, int size);

#endif /* HTTP_H */
