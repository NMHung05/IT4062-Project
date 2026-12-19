#include "dispatcher.h"
#include "net.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

/* Mỗi hàm xử lý nhận phần tham số (phần còn lại của dòng sau tên lệnh,
 * có thể là chuỗi rỗng) và trả về 1 nếu cần đóng kết nối, 0 nếu không. */
typedef int (*handler_fn)(client_t *c, char *args);

static int cmd_quit(client_t *c, char *args)
{
    (void)args;
    send_line(c, "100 BYE");
    return 1;
}

/* Bảng lệnh. Thêm lệnh mới: viết hàm cmd_xxx rồi thêm một dòng vào đây. */
static const struct {
    const char *name;
    handler_fn  fn;
} COMMANDS[] = {
    { "QUIT", cmd_quit },
};

#define NCOMMANDS (sizeof(COMMANDS) / sizeof(COMMANDS[0]))

int dispatch(client_t *c, char *line)
{
    /* Tách tên lệnh (từ đầu tiên) và phần tham số. */
    while (*line == ' ')
        line++;
    if (*line == '\0')
        return 0;                            /* dòng trống: bỏ qua */

    char *args = strchr(line, ' ');
    if (args != NULL) {
        *args++ = '\0';
        while (*args == ' ')
            args++;
    } else {
        args = line + strlen(line);          /* không có tham số: chuỗi rỗng */
    }

    printf("[>] %s:%d %s %s\n", c->ip, c->port, line, args);

    int quit = 0;
    pthread_mutex_lock(&g_lock);
    size_t i;
    for (i = 0; i < NCOMMANDS; i++) {
        if (strcasecmp(line, COMMANDS[i].name) == 0) {   /* không phân biệt hoa thường */
            quit = COMMANDS[i].fn(c, args);
            break;
        }
    }
    if (i == NCOMMANDS)
        send_line(c, "200 BAD_COMMAND");
    pthread_mutex_unlock(&g_lock);

    return quit;
}
