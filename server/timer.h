/*
 * timer.h - Luồng hẹn giờ: mỗi giây kiểm tra các lượt giữ chỗ hết hạn.
 */
#ifndef TIMER_H
#define TIMER_H

/* Tạo luồng hẹn giờ. Trả về 0 nếu thành công, -1 nếu lỗi. */
int timer_start(void);

#endif /* TIMER_H */
