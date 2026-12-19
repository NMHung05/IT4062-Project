/*
 * db.h - Mở và đóng cơ sở dữ liệu SQLite.
 */
#ifndef DB_H
#define DB_H

#include <sqlite3.h>

extern sqlite3 *g_db; /* chỉ dùng khi đang giữ g_lock */

/* Mở file DB, tạo bảng và dữ liệu mẫu nếu chưa có. Trả về 0, hoặc -1 nếu lỗi. */
int db_open(const char *path);

void db_close(void);

#endif /* DB_H */
