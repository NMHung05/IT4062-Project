/*
 * db_booking.h - Truy cập các bảng zones, seats, bookings. Gọi khi đang giữ g_lock.
 */
#ifndef DB_BOOKING_H
#define DB_BOOKING_H

/* Nạp khu và ghế vào g_zones, g_seats. Trả về 0, hoặc -1 nếu lỗi. */
int db_load_seats(void);

#endif /* DB_BOOKING_H */
