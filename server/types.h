/*
 * types.h - Cấu trúc dữ liệu dùng chung trong server.
 * Các trường khác (uid, watch, ...) sẽ được thêm dần ở các bước sau.
 */
#ifndef TYPES_H
#define TYPES_H

#include <pthread.h>
#include <netinet/in.h>

typedef struct client
{
    int fd;                   /* socket của client */
    char ip[INET_ADDRSTRLEN]; /* địa chỉ IP */
    int port;
    int logged_in;            /* 1 nếu phiên này đã đăng nhập */
    int uid;                  /* users.id, chỉ có nghĩa khi logged_in */
    int is_admin;
    struct client *next; /* danh sách liên kết các client đang kết nối */
} client_t;

/* Khóa của server : mọi truy cập dữ liệu dùng chung */
extern pthread_mutex_t g_lock;

#endif
