#include "db.h"
#include "db_booking.h"
#include "db_user.h"
#include "seat.h"
#include "unity.h"

#include <string.h>

void setUp(void)
{
    TEST_ASSERT_EQUAL_INT(0, db_open(":memory:"));
}

void tearDown(void)
{
    db_close();
}

static void run_sql(const char *sql)
{
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_exec(g_db, sql, NULL, NULL, NULL));
}

static void test_create_and_find_user(void)
{
    user_t u;
    TEST_ASSERT_EQUAL_INT(0, db_create_user("nguyenan", "abc", "Nguyễn Văn An"));
    TEST_ASSERT_EQUAL_INT(1, db_create_user("nguyenan", "xyz", "Trùng tên"));
    TEST_ASSERT_EQUAL_INT(0, db_find_user("nguyenan", &u));
    TEST_ASSERT_EQUAL_STRING("abc", u.pass_hash);
    TEST_ASSERT_FALSE(u.is_admin);
    TEST_ASSERT_FALSE(u.locked);
    TEST_ASSERT_EQUAL_INT(1, db_find_user("khongco", &u));
}

static void test_admin_and_locked_user(void)
{
    user_t u;
    run_sql("UPDATE users SET status = 'LOCKED' WHERE username = 'admin'");
    TEST_ASSERT_EQUAL_INT(0, db_find_user("admin", &u));
    TEST_ASSERT_TRUE(u.is_admin);
    TEST_ASSERT_TRUE(u.locked);
}

static void test_load_seats(void)
{
    run_sql("UPDATE seats SET status = 'LOCKED' WHERE id = 'A02'");
    TEST_ASSERT_EQUAL_INT(0, db_load_seats());
    TEST_ASSERT_EQUAL_INT(3, g_nzones);
    TEST_ASSERT_EQUAL_CHAR('A', g_zones[0].id);
    TEST_ASSERT_EQUAL_STRING("Khu yên tĩnh", g_zones[0].description);
    TEST_ASSERT_EQUAL_INT(50, g_nseats);
    TEST_ASSERT_EQUAL_STRING("A01", g_seats[0].id);
    TEST_ASSERT_FALSE(g_seats[0].locked);
    TEST_ASSERT_TRUE(g_seats[1].locked);
    TEST_ASSERT_EQUAL_STRING("C10", g_seats[49].id);
    TEST_ASSERT_EQUAL_CHAR('C', g_seats[49].zone);
}

static void test_missing_table(void)
{
    user_t u;
    run_sql("PRAGMA foreign_keys = OFF; DROP TABLE users; DROP TABLE seats");
    TEST_ASSERT_EQUAL_INT(-1, db_create_user("nguyenan", "abc", "An"));
    TEST_ASSERT_EQUAL_INT(-1, db_find_user("nguyenan", &u));
    TEST_ASSERT_EQUAL_INT(-1, db_load_seats());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_create_and_find_user);
    RUN_TEST(test_admin_and_locked_user);
    RUN_TEST(test_load_seats);
    RUN_TEST(test_missing_table);
    return UNITY_END();
}
