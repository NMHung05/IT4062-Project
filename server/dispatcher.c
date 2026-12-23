#include "dispatcher.h"
#include "account.h"
#include "booking.h"
#include "net.h"
#include "seat.h"
#include "waitlist.h"
#include "watch.h"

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

typedef struct {
    const char *name;
    handler_fn fn;
    int min_args, max_args;
    int need_login;
    int rest; /* 1 nếu tham số cuối được chứa dấu cách */
} command_t;

static const command_t COMMANDS[] = {
    { "REGISTER",    cmd_register,    3, 3, 0, 1 },
    { "LOGIN",       cmd_login,       2, 2, 0, 0 },
    { "LOGOUT",      cmd_logout,      0, 0, 1, 0 },
    { "PROFILE",     cmd_profile,     0, 0, 1, 0 },
    { "UPDATE_NAME", cmd_update_name, 1, 1, 1, 1 },
    { "CHPASS",      cmd_chpass,      2, 2, 1, 0 },
    { "ZONES",       cmd_zones,       0, 0, 1, 0 },
    { "SEATS",       cmd_seats,       3, 3, 1, 0 },
    { "SEARCH",      cmd_search,      3, 3, 1, 0 },
    { "HOLD",        cmd_hold,        3, 3, 1, 0 },
    { "CONFIRM",     cmd_confirm,     1, 1, 1, 0 },
    { "RELEASE",     cmd_release,     1, 1, 1, 0 },
    { "MYBOOKINGS",  cmd_mybookings,  0, 0, 1, 0 },
    { "CANCEL",      cmd_cancel,      1, 1, 1, 0 },
    { "HISTORY",     cmd_history,     0, 1, 1, 0 },
    { "WATCH",       cmd_watch,       2, 2, 1, 0 },
    { "UNWATCH",     cmd_unwatch,     2, 2, 1, 0 },
    { "WAIT",        cmd_wait,        3, 3, 1, 0 },
    { "UNWAIT",      cmd_unwait,      1, 1, 1, 0 },
    { "MYWAITS",     cmd_mywaits,     0, 0, 1, 0 },
    { "QUIT",        cmd_quit,        0, 0, 0, 0 },
};

#define NCOMMANDS (int)(sizeof(COMMANDS) / sizeof(COMMANDS[0]))

static int find_command(const char *name)
{
    for (int i = 0; i < NCOMMANDS; i++)
        if (strcasecmp(name, COMMANDS[i].name) == 0)
            return i;
    return -1;
}

/* Lấy từ tiếp theo và dời *p qua từ đó, trả về NULL nếu đã hết dòng.
 * Nếu rest khác 0 thì lấy hết phần còn lại của dòng. */
static char *next_word(char **p, int rest)
{
    char *s = *p;
    while (*s == ' ')
        s++;
    if (*s == '\0')
        return NULL;

    char *word = s;
    while (*s != '\0' && (rest || *s != ' '))
        s++;
    if (*s == ' ')
        *s++ = '\0';
    *p = s;
    return word;
}

int dispatch(client_t *c, char *line)
{
    char *p = line;
    char *name = next_word(&p, 0);
    if (name == NULL)
        return 0;

    /* Không in tham số vì có thể chứa mật khẩu. */
    printf("[>] %s:%d %s\n", c->ip, c->port, name);

    int quit = 0;
    int i = find_command(name);
    char *argv[MAX_ARGS];
    int argc = 0;
    if (i != -1) {
        int max = COMMANDS[i].max_args;
        while (argc < max) {
            char *arg = next_word(&p, COMMANDS[i].rest && argc == max - 1);
            if (arg == NULL)
                break;
            argv[argc++] = arg;
        }
        if (next_word(&p, 0) != NULL)
            argc++; /* thừa tham số */
    }

    pthread_mutex_lock(&g_lock);
    if (i == -1)
        send_line(c, "200 BAD_COMMAND");
    else if (COMMANDS[i].need_login && !c->logged_in)
        send_line(c, "201 NOT_LOGGED_IN");
    else if (argc < COMMANDS[i].min_args || argc > COMMANDS[i].max_args)
        send_line(c, "200 BAD_COMMAND");
    else
        quit = COMMANDS[i].fn(c, argc, argv);
    pthread_mutex_unlock(&g_lock);

    return quit;
}
