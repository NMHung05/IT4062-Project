/*
 * account.h - Các lệnh về tài khoản.
 */
#ifndef ACCOUNT_H
#define ACCOUNT_H

#include "types.h"

int cmd_register(client_t *c, int argc, char *argv[]);
int cmd_login(client_t *c, int argc, char *argv[]);
int cmd_logout(client_t *c, int argc, char *argv[]);
int cmd_profile(client_t *c, int argc, char *argv[]);
int cmd_update_name(client_t *c, int argc, char *argv[]);
int cmd_chpass(client_t *c, int argc, char *argv[]);

#endif /* ACCOUNT_H */
