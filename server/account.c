#include "account.h"
#include "booking.h"
#include "db_user.h"
#include "net.h"

#include <ctype.h>
#include <openssl/sha.h>
#include <stdio.h>
#include <string.h>

#define MAX_LOGIN_FAILS 5
#define HASH_HEX_LEN (2 * SHA256_DIGEST_LENGTH + 1)

/* 4-20 ký tự chữ hoặc số */
static int valid_username(const char *s)
{
    size_t len = strlen(s);
    if (len < 4 || len > 20)
        return 0;
    for (; *s != '\0'; s++)
        if (!isalnum((unsigned char)*s))
            return 0;
    return 1;
}

/* 6-32 ký tự ASCII in được, không có dấu cách */
static int valid_password(const char *s)
{
    size_t len = strlen(s);
    if (len < 6 || len > 32)
        return 0;
    for (; *s != '\0'; s++)
        if (!isgraph((unsigned char)*s))
            return 0;
    return 1;
}

/* 1-64 byte UTF-8, không có ký tự điều khiển */
static int valid_fullname(const char *s)
{
    size_t len = strlen(s);
    if (len < 1 || len > 64)
        return 0;
    for (; *s != '\0'; s++)
        if (iscntrl((unsigned char)*s))
            return 0;
    return 1;
}

static void hash_password(const char *pass, char hex[HASH_HEX_LEN])
{
    unsigned char md[SHA256_DIGEST_LENGTH];
    SHA256((const unsigned char *)pass, strlen(pass), md);
    for (int i = 0; i < SHA256_DIGEST_LENGTH; i++)
        sprintf(hex + 2 * i, "%02x", md[i]);
}

/* REGISTER <user> <pass> <họ tên> */
int cmd_register(client_t *c, int argc, char *argv[])
{
    (void)argc;
    if (c->logged_in)
    {
        send_line(c, "202 ALREADY_LOGGED_IN");
        return 0;
    }
    if (!valid_username(argv[0]) || !valid_password(argv[1]) || !valid_fullname(argv[2]))
    {
        send_line(c, "211 INVALID_INPUT");
        return 0;
    }

    char hash[HASH_HEX_LEN];
    hash_password(argv[1], hash);

    int ret = db_create_user(argv[0], hash, argv[2]);
    if (ret == 0)
        send_line(c, "100 OK");
    else if (ret == 1)
        send_line(c, "210 USERNAME_TAKEN");
    else
        send_line(c, "999 UNKNOWN_ERROR");
    return 0;
}

/* LOGIN <user> <pass> */
int cmd_login(client_t *c, int argc, char *argv[])
{
    (void)argc;
    if (c->logged_in)
    {
        send_line(c, "202 ALREADY_LOGGED_IN");
        return 0;
    }

    char hash[HASH_HEX_LEN];
    hash_password(argv[1], hash);

    user_t u;
    int ret = db_find_user(argv[0], &u);
    if (ret == -1)
    {
        send_line(c, "999 UNKNOWN_ERROR");
    }
    else if (ret == 1 || strcmp(hash, u.pass_hash) != 0)
    {
        send_line(c, "212 WRONG_CREDENTIALS");
        if (++c->fails == MAX_LOGIN_FAILS)
        {
            send_line(c, "690 KICKED WRONG_PASSWORD");
            return 1; /* đóng kết nối */
        }
    }
    else if (u.locked)
    {
        send_line(c, "214 ACCOUNT_LOCKED");
    }
    else if (net_find_user(u.id) != NULL)
    {
        send_line(c, "213 ACCOUNT_IN_USE");
    }
    else
    {
        c->fails = 0;
        c->logged_in = 1;
        c->uid = u.id;
        c->is_admin = u.is_admin;
        send_line(c, u.is_admin ? "100 OK ADMIN" : "100 OK USER");
    }
    return 0;
}

/* LOGOUT */
int cmd_logout(client_t *c, int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    c->nwatch = 0;
    c->logged_in = 0;
    release_holds_of(c->uid);
    c->uid = 0;
    c->is_admin = 0;
    send_line(c, "100 OK");
    return 0;
}

/* PROFILE */
int cmd_profile(client_t *c, int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    profile_t p;
    char line[128];
    if (db_get_profile(c->uid, &p) == 0)
    {
        snprintf(line, sizeof(line), "100 %s %d %s", p.username, p.nbookings, p.fullname);
        send_line(c, line);
    }
    else
    {
        send_line(c, "999 UNKNOWN_ERROR");
    }
    return 0;
}

/* UPDATE_NAME <họ tên mới> */
int cmd_update_name(client_t *c, int argc, char *argv[])
{
    (void)argc;
    if (!valid_fullname(argv[0]))
        send_line(c, "211 INVALID_INPUT");
    else if (db_update_name(c->uid, argv[0]) == 0)
        send_line(c, "100 OK");
    else
        send_line(c, "999 UNKNOWN_ERROR");
    return 0;
}

/* CHPASS <pass cũ> <pass mới> */
int cmd_chpass(client_t *c, int argc, char *argv[])
{
    (void)argc;
    if (!valid_password(argv[1]))
    {
        send_line(c, "211 INVALID_INPUT");
        return 0;
    }

    char old_hash[HASH_HEX_LEN], new_hash[HASH_HEX_LEN];
    hash_password(argv[0], old_hash);
    hash_password(argv[1], new_hash);

    int ret = db_change_pass(c->uid, old_hash, new_hash);
    if (ret == 0)
        send_line(c, "100 OK");
    else if (ret == 1)
        send_line(c, "212 WRONG_CREDENTIALS");
    else
        send_line(c, "999 UNKNOWN_ERROR");
    return 0;
}
