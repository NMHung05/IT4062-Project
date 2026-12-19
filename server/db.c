#include "db.h"

#include <stdio.h>

sqlite3 *g_db = NULL;

/* Chạy toàn bộ câu lệnh trong một file .sql. */
static int run_sql_file(const char *path)
{
    static char sql[16384];

    FILE *f = fopen(path, "r");
    if (f == NULL) {
        perror(path);
        return -1;
    }
    size_t n = fread(sql, 1, sizeof(sql) - 1, f);
    fclose(f);
    if (n == sizeof(sql) - 1) {
        printf("%s: file quá dài\n", path);
        return -1;
    }
    sql[n] = '\0';

    if (sqlite3_exec(g_db, sql, NULL, NULL, NULL) != SQLITE_OK) {
        printf("%s: %s\n", path, sqlite3_errmsg(g_db));
        return -1;
    }
    return 0;
}

int db_open(const char *path)
{
    if (sqlite3_open(path, &g_db) != SQLITE_OK) {
        printf("Không mở được %s: %s\n", path, sqlite3_errmsg(g_db));
        db_close();
        return -1;
    }
    if (run_sql_file("data/schema.sql") == -1 || run_sql_file("data/seed.sql") == -1) {
        db_close();
        return -1;
    }
    return 0;
}

void db_close(void)
{
    sqlite3_close(g_db);
    g_db = NULL;
}
