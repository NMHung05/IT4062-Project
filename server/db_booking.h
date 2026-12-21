/*
 * db_booking.h - Truy cập các bảng zones, seats, bookings. Gọi khi đang giữ g_lock.
 */
#ifndef DB_BOOKING_H
#define DB_BOOKING_H

#include "seat.h"

/* Nạp khu và ghế vào g_zones, g_seats. Trả về 0, hoặc -1 nếu lỗi. */
int db_load_seats(void);

/* Nạp các lượt đặt còn hiệu lực (BOOKED, từ hôm nay trở đi) vào g_bookings. */
int db_load_bookings(void);

/* Ghi lượt đặt vào bookings và booking_slots trong một transaction.
 * Trả về mã lượt đặt (> 0), hoặc -1 nếu lỗi. */
int db_insert_booking(int uid, const char *seat_id, int date, int h1, int h2);

/* Các lượt đặt chưa kết thúc của uid, sắp theo ngày và giờ.
 * today dạng YYYYMMDD, hour là giờ hiện tại. Trả về số lượt (tối đa max), hoặc -1 nếu lỗi. */
int db_my_bookings(int uid, int today, int hour, booking_t *out, int max);

/* Hủy lượt đặt bid của uid: đổi status sang CANCELLED và xóa các dòng booking_slots,
 * trong một transaction. Trả về 0, hoặc -1 nếu lỗi. */
int db_cancel_booking(int bid, int uid);

typedef struct {
    booking_t b;
    int cancelled; /* 1: CANCELLED, 0: DONE */
} history_t;

/* Các lượt đã hủy hoặc đã kết thúc của uid, mới nhất trước, tối đa max lượt.
 * Đây là phần bù của db_my_bookings. Trả về số lượt, hoặc -1 nếu lỗi. */
int db_history(int uid, int today, int hour, history_t *out, int max);

#endif /* DB_BOOKING_H */
