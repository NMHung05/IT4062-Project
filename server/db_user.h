/*
 * db_user.h - Truy cập bảng users. Gọi khi đang giữ g_lock.
 */
#ifndef DB_USER_H
#define DB_USER_H

typedef struct {
    int id;
    char pass_hash[65];
    int is_admin;
    int locked; /* bị admin khóa */
} user_t;

/* Trả về 0 nếu thành công, 1 nếu trùng username, -1 nếu lỗi. */
int db_create_user(const char *username, const char *pass_hash, const char *fullname);

/* Trả về 0 nếu tìm thấy, 1 nếu không có, -1 nếu lỗi. */
int db_find_user(const char *username, user_t *u);

#endif /* DB_USER_H */
