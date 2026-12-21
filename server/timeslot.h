/*
 * timeslot.h - Kiểm tra ngày và khung giờ. Ngày lưu dạng số YYYYMMDD.
 * Các hàm nhận now phải gọi khi đang giữ g_lock vì localtime() dùng biến chung.
 */
#ifndef TIMESLOT_H
#define TIMESLOT_H

#include <time.h>

#define OPEN_HOUR  7
#define CLOSE_HOUR 21
#define MAX_HOURS  4
#define DAYS_AHEAD 7 /* tính cả hôm nay */
#define CANCEL_MINUTES 15 /* hủy trước giờ bắt đầu ít nhất 15 phút */

/* Đọc "YYYY-MM-DD", trả về 0 nếu sai định dạng. */
int parse_date(const char *s);

/* Ghi ngày YYYYMMDD ra dạng "YYYY-MM-DD", out cần ít nhất 11 byte. */
void format_date(int date, char *out);

/* Đọc "HH-HH", trả về 1 nếu đúng định dạng. */
int parse_hours(const char *s, int *h1, int *h2);

/* Ngày sau hôm nay i ngày. */
int date_after(time_t now, int i);

/* 1 nếu ngày nằm trong 7 ngày tới, tính cả hôm nay. */
int date_in_range(int date, time_t now);

/* 1 nếu khung giờ xem được (SEATS, SEARCH). */
int slot_viewable(int date, int h1, int h2, time_t now);

/* 1 nếu khung giờ đặt được (HOLD, WAIT): xem được và chưa bắt đầu. */
int slot_bookable(int date, int h1, int h2, time_t now);

/* 1 nếu còn ít nhất CANCEL_MINUTES phút nữa mới tới h1 giờ ngày date. */
int can_cancel(int date, int h1, time_t now);

#endif /* TIMESLOT_H */
