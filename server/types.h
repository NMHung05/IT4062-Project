/*
 * types.h - Cấu trúc dữ liệu dùng chung trong server.
 */
#ifndef TYPES_H
#define TYPES_H

#include <pthread.h>
#include <netinet/in.h>

#define MAX_WATCH 4

typedef struct {
    char zone;
    int date; /* YYYYMMDD */
} watch_t;

typedef struct client
{
    int fd;                   /* socket của client */
    char ip[INET_ADDRSTRLEN]; /* địa chỉ IP */
    int port;
    int logged_in;            /* 1 nếu phiên này đã đăng nhập */
    int uid;                  /* users.id, chỉ có nghĩa khi logged_in */
    int is_admin;
    int fails;                /* số lần LOGIN sai liên tiếp */
    watch_t watch[MAX_WATCH]; /* các cặp (khu, ngày) đang WATCH */
    int nwatch;
    struct client *next; /* danh sách liên kết các client đang kết nối */
} client_t;

/* Khóa của server : mọi truy cập dữ liệu dùng chung */
extern pthread_mutex_t g_lock;

#endif
