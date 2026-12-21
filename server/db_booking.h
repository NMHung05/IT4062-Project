/*
 * db_booking.h - Truy cập các bảng zones, seats, bookings. Gọi khi đang giữ g_lock.
 */
#ifndef DB_BOOKING_H
#define DB_BOOKING_H

/* Nạp khu và ghế vào g_zones, g_seats. Trả về 0, hoặc -1 nếu lỗi. */
int db_load_seats(void);

/* Nạp các lượt đặt còn hiệu lực (BOOKED, từ hôm nay trở đi) vào g_bookings. */
int db_load_bookings(void);

/* Ghi lượt đặt vào bookings và booking_slots trong một transaction.
 * Trả về mã lượt đặt (> 0), hoặc -1 nếu lỗi. */
int db_insert_booking(int uid, const char *seat_id, int date, int h1, int h2);

#endif /* DB_BOOKING_H */
