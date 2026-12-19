#include "db_user.h"
#include "db.h"

#include <stdio.h>
#include <string.h>

int db_create_user(const char *username, const char *pass_hash, const char *fullname)
{
    const char *sql = "INSERT INTO users (username, pass_hash, fullname) VALUES (?, ?, ?)";
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(g_db, sql, -1, &st, NULL) != SQLITE_OK) {
        printf("db_create_user: %s\n", sqlite3_errmsg(g_db));
        return -1;
    }
    sqlite3_bind_text(st, 1, username, -1, SQLITE_STATIC);
    sqlite3_bind_text(st, 2, pass_hash, -1, SQLITE_STATIC);
    sqlite3_bind_text(st, 3, fullname, -1, SQLITE_STATIC);

    int ret = sqlite3_step(st);
    sqlite3_finalize(st);
    if (ret == SQLITE_DONE)
        return 0;
    if (ret == SQLITE_CONSTRAINT)
        return 1;
    printf("db_create_user: %s\n", sqlite3_errmsg(g_db));
    return -1;
}

int db_find_user(const char *username, user_t *u)
{
    const char *sql = "SELECT id, pass_hash, role, status FROM users WHERE username = ?";
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(g_db, sql, -1, &st, NULL) != SQLITE_OK) {
        printf("db_find_user: %s\n", sqlite3_errmsg(g_db));
        return -1;
    }
    sqlite3_bind_text(st, 1, username, -1, SQLITE_STATIC);

    int ret = sqlite3_step(st);
    if (ret == SQLITE_ROW) {
        u->id = sqlite3_column_int(st, 0);
        snprintf(u->pass_hash, sizeof(u->pass_hash), "%s", (const char *)sqlite3_column_text(st, 1));
        u->is_admin = strcmp((const char *)sqlite3_column_text(st, 2), "ADMIN") == 0;
        u->locked = strcmp((const char *)sqlite3_column_text(st, 3), "LOCKED") == 0;
    } else if (ret != SQLITE_DONE) {
        printf("db_find_user: %s\n", sqlite3_errmsg(g_db));
    }
    sqlite3_finalize(st);

    if (ret == SQLITE_ROW)
        return 0;
    return ret == SQLITE_DONE ? 1 : -1;
}
