/*
 * db_user.h - Truy cập bảng users. Gọi khi đang giữ g_lock.
 */
#ifndef DB_USER_H
#define DB_USER_H

typedef struct {
    int id;
    char pass_hash[65];
    int is_admin;
    int locked; /* status = 'LOCKED' trong DB */
} user_t;

typedef struct {
    char username[21];
    char fullname[65];
    int nbookings; /* không tính lượt đã hủy */
} profile_t;

/* Trả về 0 nếu thành công, 1 nếu trùng username, -1 nếu lỗi. */
int db_create_user(const char *username, const char *pass_hash, const char *fullname);

/* Trả về 0 nếu tìm thấy, 1 nếu không có, -1 nếu lỗi. */
int db_find_user(const char *username, user_t *u);

/* Trả về 0 nếu thành công, -1 nếu lỗi. */
int db_get_profile(int uid, profile_t *p);
int db_update_name(int uid, const char *fullname);

/* Trả về 0 nếu thành công, 1 nếu sai mật khẩu cũ, -1 nếu lỗi. */
int db_change_pass(int uid, const char *old_hash, const char *new_hash);

#endif /* DB_USER_H */
