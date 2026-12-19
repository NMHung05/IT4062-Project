#include "dispatcher.h"
#include "account.h"
#include "net.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#define MAX_ARGS 4

/* Hàm xử lý lệnh, trả về 1 nếu cần đóng kết nối. */
typedef int (*handler_fn)(client_t *c, int argc, char *argv[]);

static int cmd_quit(client_t *c, int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    send_line(c, "100 BYE");
    return 1;
}

static const struct {
    const char *name;
    handler_fn fn;
    int nargs;
    int need_login;
    int rest; /* 1 nếu tham số cuối được chứa dấu cách */
} COMMANDS[] = {
    { "REGISTER", cmd_register, 3, 0, 1 },
    { "LOGIN",    cmd_login,    2, 0, 0 },
    { "LOGOUT",   cmd_logout,   0, 1, 0 },
    { "QUIT",     cmd_quit,     0, 0, 0 },
};

#define NCOMMANDS (int)(sizeof(COMMANDS) / sizeof(COMMANDS[0]))

static int find_command(const char *name)
{
    for (int i = 0; i < NCOMMANDS; i++)
        if (strcasecmp(name, COMMANDS[i].name) == 0)
            return i;
    return -1;
}

/* Tách tối đa max tham số theo dấu cách, trả về số tham số tìm được.
 * Nếu rest khác 0, tham số cuối lấy hết phần còn lại của dòng. */
static int split_args(char **save, char *argv[], int max, int rest)
{
    int argc = 0;
    while (argc < max) {
        int last = rest && argc == max - 1;
        char *arg = strtok_r(NULL, last ? "" : " ", save);
        if (arg == NULL)
            break;
        arg += strspn(arg, " "); /* bỏ dấu cách ở đầu */
        if (*arg == '\0')
            break;
        argv[argc++] = arg;
    }
    return argc;
}

int dispatch(client_t *c, char *line)
{
    char *save;
    char *name = strtok_r(line, " ", &save);
    if (name == NULL)
        return 0;

    /* Không in tham số vì có thể chứa mật khẩu. */
    printf("[>] %s:%d %s\n", c->ip, c->port, name);

    int quit = 0;
    int i = find_command(name);
    char *argv[MAX_ARGS];
    int argc = 0;
    if (i != -1) {
        argc = split_args(&save, argv, COMMANDS[i].nargs, COMMANDS[i].rest);
        if (strtok_r(NULL, " ", &save) != NULL)
            argc++; /* thừa tham số */
    }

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
