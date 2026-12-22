#include "account.h"
#include "db.h"
#include "db_booking.h"
#include "unity.h"

#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static client_t an;
static int peer;
static char out[256];

void setUp(void)
{
    int fds[2];
    TEST_ASSERT_EQUAL_INT(0, db_open(":memory:"));
    TEST_ASSERT_EQUAL_INT(0, db_load_seats());
    TEST_ASSERT_EQUAL_INT(0, socketpair(AF_UNIX, SOCK_STREAM, 0, fds));
    memset(&an, 0, sizeof(an));
    an.fd = fds[0];
    peer = fds[1];
}

void tearDown(void)
{
    db_close();
    close(an.fd);
    close(peer);
}

/* Gọi hàm xử lý lệnh, kiểm tra giá trị trả về và phản hồi. */
static void check(int (*fn)(client_t *, int, char **), char *a, char *b, char *c, int quit, const char *want)
{
    char *argv[] = { a, b, c };
    TEST_ASSERT_EQUAL_INT(quit, fn(&an, 3, argv));
    int n = recv(peer, out, sizeof(out) - 1, 0);
    out[n > 0 ? n : 0] = '\0';
    TEST_ASSERT_EQUAL_STRING(want, out);
}

static void login_an(void)
{
    check(cmd_register, "nguyenan", "123456", "Nguyễn Văn An", 0, "100 OK\r\n");
    check(cmd_login, "nguyenan", "123456", NULL, 0, "100 OK USER\r\n");
}

static void test_register(void)
{
    check(cmd_register, "abc", "123456", "An", 0, "211 INVALID_INPUT\r\n");
    check(cmd_register, "a_bcd", "123456", "An", 0, "211 INVALID_INPUT\r\n");
    check(cmd_register, "nguyenan", "12345", "An", 0, "211 INVALID_INPUT\r\n");
    check(cmd_register, "nguyenan", "12345é", "An", 0, "211 INVALID_INPUT\r\n");
    check(cmd_register, "nguyenan", "123456", "", 0, "211 INVALID_INPUT\r\n");
    check(cmd_register, "nguyenan", "123456", "A\tn", 0, "211 INVALID_INPUT\r\n");
    login_an();
    check(cmd_register, "binhtran", "123456", "Bình", 0, "202 ALREADY_LOGGED_IN\r\n");
    check(cmd_logout, NULL, NULL, NULL, 0, "100 OK\r\n");
    check(cmd_register, "nguyenan", "123456", "An", 0, "210 USERNAME_TAKEN\r\n");
}

static void test_login(void)
{
    check(cmd_login, "admin", "admin123", NULL, 0, "100 OK ADMIN\r\n");
    TEST_ASSERT_TRUE(an.is_admin);
    check(cmd_login, "admin", "admin123", NULL, 0, "202 ALREADY_LOGGED_IN\r\n");
    check(cmd_logout, NULL, NULL, NULL, 0, "100 OK\r\n");
    TEST_ASSERT_FALSE(an.logged_in || an.is_admin);
    sqlite3_exec(g_db, "UPDATE users SET status = 'LOCKED'", NULL, NULL, NULL);
    check(cmd_login, "admin", "admin123", NULL, 0, "214 ACCOUNT_LOCKED\r\n");
}

static void test_login_fails(void)
{
    /* Đăng nhập đúng thì đếm lại từ đầu. */
    for (int i = 0; i < 4; i++)
        check(cmd_login, "admin", "sai", NULL, 0, "212 WRONG_CREDENTIALS\r\n");
    check(cmd_login, "admin", "admin123", NULL, 0, "100 OK ADMIN\r\n");
    check(cmd_logout, NULL, NULL, NULL, 0, "100 OK\r\n");

    for (int i = 0; i < 4; i++)
        check(cmd_login, i % 2 ? "admin" : "khongco", "sai", NULL, 0, "212 WRONG_CREDENTIALS\r\n");
    check(cmd_login, "admin", "sai", NULL, 1, "212 WRONG_CREDENTIALS\r\n690 KICKED WRONG_PASSWORD\r\n");
}

static void test_profile(void)
{
    login_an();
    check(cmd_profile, NULL, NULL, NULL, 0, "100 nguyenan 0 Nguyễn Văn An\r\n");
    db_insert_booking(an.uid, "A01", 20991201, 8, 10);
    int id = db_insert_booking(an.uid, "A02", 20991202, 8, 10);
    check(cmd_profile, NULL, NULL, NULL, 0, "100 nguyenan 2 Nguyễn Văn An\r\n");
    db_cancel_booking(id, an.uid);
    check(cmd_update_name, "", NULL, NULL, 0, "211 INVALID_INPUT\r\n");
    check(cmd_update_name, "Trần An", NULL, NULL, 0, "100 OK\r\n");
    check(cmd_profile, NULL, NULL, NULL, 0, "100 nguyenan 1 Trần An\r\n");
}

static void test_chpass(void)
{
    login_an();
    check(cmd_chpass, "123456", "ngan", NULL, 0, "211 INVALID_INPUT\r\n");
    check(cmd_chpass, "saipass", "654321", NULL, 0, "212 WRONG_CREDENTIALS\r\n");
    check(cmd_chpass, "123456", "654321", NULL, 0, "100 OK\r\n");
    check(cmd_logout, NULL, NULL, NULL, 0, "100 OK\r\n");
    check(cmd_login, "nguyenan", "123456", NULL, 0, "212 WRONG_CREDENTIALS\r\n");
    check(cmd_login, "nguyenan", "654321", NULL, 0, "100 OK USER\r\n");
    check(cmd_logout, NULL, NULL, NULL, 0, "100 OK\r\n");
    /* Tài khoản khác không bị đổi theo. */
    check(cmd_login, "admin", "admin123", NULL, 0, "100 OK ADMIN\r\n");
}

static void test_db_error(void)
{
    login_an();
    sqlite3_exec(g_db, "PRAGMA foreign_keys = OFF; DROP TABLE users", NULL, NULL, NULL);
    check(cmd_profile, NULL, NULL, NULL, 0, "999 UNKNOWN_ERROR\r\n");
    check(cmd_update_name, "An", NULL, NULL, 0, "999 UNKNOWN_ERROR\r\n");
    check(cmd_chpass, "123456", "654321", NULL, 0, "999 UNKNOWN_ERROR\r\n");
    check(cmd_logout, NULL, NULL, NULL, 0, "100 OK\r\n");
    check(cmd_login, "admin", "admin123", NULL, 0, "999 UNKNOWN_ERROR\r\n");
    check(cmd_register, "binhtran", "123456", "Bình", 0, "999 UNKNOWN_ERROR\r\n");
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_register);
    RUN_TEST(test_login);
    RUN_TEST(test_login_fails);
    RUN_TEST(test_profile);
    RUN_TEST(test_chpass);
    RUN_TEST(test_db_error);
    return UNITY_END();
}
