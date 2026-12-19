#include "dispatcher.h"
#include "net.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#define MAX_ARGS 4

/* Mỗi hàm xử lý nhận các tham số đã tách sẵn (giống argc, argv của main,
 * nhưng không tính tên lệnh). Trả về 1 nếu cần đóng kết nối, 0 nếu không. */
typedef int (*handler_fn)(client_t *c, int argc, char *argv[]);

static int cmd_logout(client_t *c, int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    c->logged_in = 0;
    send_line(c, "100 OK");
    return 0;
}

static int cmd_quit(client_t *c, int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    send_line(c, "100 BYE");
    return 1;
}

/* Bảng lệnh. Thêm lệnh mới: viết hàm cmd_xxx rồi thêm một dòng vào đây. */
static const struct {
    const char *name;
    handler_fn fn;
    int nargs;      /* số tham số bắt buộc */
    int need_login; /* 1 nếu phải đăng nhập trước */
} COMMANDS[] = {
    { "LOGOUT", cmd_logout, 0, 1 },
    { "QUIT",   cmd_quit,   0, 0 },
};

#define NCOMMANDS (int)(sizeof(COMMANDS) / sizeof(COMMANDS[0]))

/* Tìm lệnh trong bảng, không phân biệt hoa thường. Trả về -1 nếu không có. */
static int find_command(const char *name)
{
    for (int i = 0; i < NCOMMANDS; i++)
        if (strcasecmp(name, COMMANDS[i].name) == 0)
            return i;
    return -1;
}

int dispatch(client_t *c, char *line)
{
    /* Tách tên lệnh và các tham số theo dấu cách. */
    char *save;
    char *name = strtok_r(line, " ", &save);
    if (name == NULL)
        return 0; /* dòng trống: bỏ qua */

    char *argv[MAX_ARGS];
    int argc = 0;
    char *arg;
    while ((arg = strtok_r(NULL, " ", &save)) != NULL) {
        if (argc < MAX_ARGS)
            argv[argc] = arg;
        argc++; /* vẫn đếm phần thừa để báo lỗi */
    }

    /* Không in tham số vì có thể chứa mật khẩu. */
    printf("[>] %s:%d %s\n", c->ip, c->port, name);

    int quit = 0;
    int i = find_command(name);

    pthread_mutex_lock(&g_lock);
    if (i == -1)
        send_line(c, "200 BAD_COMMAND");
    else if (COMMANDS[i].need_login && !c->logged_in)
        send_line(c, "201 NOT_LOGGED_IN");
    else if (argc != COMMANDS[i].nargs)
        send_line(c, "200 BAD_COMMAND");
    else
        quit = COMMANDS[i].fn(c, argc, argv);
    pthread_mutex_unlock(&g_lock);

    return quit;
}
