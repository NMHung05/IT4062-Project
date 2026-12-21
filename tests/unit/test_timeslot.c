#include "timeslot.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static time_t at(int y, int m, int d, int hour, int min)
{
    struct tm t = { 0 };
    t.tm_year = y - 1900;
    t.tm_mon = m - 1;
    t.tm_mday = d;
    t.tm_hour = hour;
    t.tm_min = min;
    t.tm_isdst = -1;
    return mktime(&t);
}

static void test_parse_date(void)
{
    TEST_ASSERT_EQUAL_INT(20261201, parse_date("2026-12-01"));
    TEST_ASSERT_EQUAL_INT(0, parse_date(""));
    TEST_ASSERT_EQUAL_INT(0, parse_date("2026-12-1"));
    TEST_ASSERT_EQUAL_INT(0, parse_date("2026/12/01"));
    TEST_ASSERT_EQUAL_INT(0, parse_date("01-12-2026"));
    TEST_ASSERT_EQUAL_INT(0, parse_date("2026-13-01"));
    TEST_ASSERT_EQUAL_INT(0, parse_date("2026-12-00"));
    TEST_ASSERT_EQUAL_INT(0, parse_date("2026-1a-01"));
    TEST_ASSERT_EQUAL_INT(0, parse_date("2026-12-011"));
}

static void test_parse_hours(void)
{
    int h1, h2;
    TEST_ASSERT_TRUE(parse_hours("08-10", &h1, &h2));
    TEST_ASSERT_EQUAL_INT(8, h1);
    TEST_ASSERT_EQUAL_INT(10, h2);
    TEST_ASSERT_FALSE(parse_hours("8-10", &h1, &h2));
    TEST_ASSERT_FALSE(parse_hours("08:10", &h1, &h2));
    TEST_ASSERT_FALSE(parse_hours("xx-10", &h1, &h2));
    TEST_ASSERT_FALSE(parse_hours("08-1x", &h1, &h2));
    TEST_ASSERT_FALSE(parse_hours("08-100", &h1, &h2));
}

static void test_date_after(void)
{
    TEST_ASSERT_EQUAL_INT(20261220, date_after(at(2026, 12, 20, 0, 0), 0));
    TEST_ASSERT_EQUAL_INT(20270103, date_after(at(2026, 12, 28, 23, 59), 6));
    TEST_ASSERT_EQUAL_INT(20280229, date_after(at(2028, 2, 28, 9, 0), 1));
}

static void test_date_in_range(void)
{
    time_t now = at(2027, 2, 25, 8, 10);
    TEST_ASSERT_FALSE(date_in_range(20270224, now));
    TEST_ASSERT_TRUE(date_in_range(20270225, now));
    TEST_ASSERT_FALSE(date_in_range(20270230, now)); /* không có ngày 30/2 */
    TEST_ASSERT_TRUE(date_in_range(20270303, now));
    TEST_ASSERT_FALSE(date_in_range(20270304, now));
}

static void test_slot_viewable(void)
{
    time_t now = at(2026, 12, 1, 8, 10);
    TEST_ASSERT_TRUE(slot_viewable(20261201, 7, 11, now)); /* đã qua vẫn xem được */
    TEST_ASSERT_TRUE(slot_viewable(20261201, 17, 21, now));
    TEST_ASSERT_FALSE(slot_viewable(20261201, 6, 8, now));
    TEST_ASSERT_FALSE(slot_viewable(20261201, 20, 22, now));
    TEST_ASSERT_FALSE(slot_viewable(20261201, 8, 13, now));
    TEST_ASSERT_FALSE(slot_viewable(20261201, 10, 10, now));
    TEST_ASSERT_FALSE(slot_viewable(20261201, 10, 8, now));
    TEST_ASSERT_FALSE(slot_viewable(20261208, 8, 10, now));
}

static void test_slot_bookable(void)
{
    time_t now = at(2026, 12, 1, 8, 10);
    TEST_ASSERT_FALSE(slot_bookable(20261201, 7, 9, now));
    TEST_ASSERT_FALSE(slot_bookable(20261201, 8, 10, now));
    TEST_ASSERT_TRUE(slot_bookable(20261201, 9, 11, now));
    TEST_ASSERT_TRUE(slot_bookable(20261202, 8, 10, now));
    TEST_ASSERT_FALSE(slot_bookable(20261202, 8, 13, now));
    TEST_ASSERT_FALSE(slot_bookable(20261201, 9, 11, at(2026, 12, 1, 9, 0)));
}

static void test_can_cancel(void)
{
    TEST_ASSERT_TRUE(can_cancel(20261201, 9, at(2026, 12, 1, 8, 45)));
    TEST_ASSERT_FALSE(can_cancel(20261201, 9, at(2026, 12, 1, 8, 46)));
    TEST_ASSERT_FALSE(can_cancel(20261201, 9, at(2026, 12, 1, 10, 0)));
    TEST_ASSERT_TRUE(can_cancel(20261202, 7, at(2026, 12, 1, 23, 59)));
    TEST_ASSERT_TRUE(can_cancel(20270101, 7, at(2026, 12, 31, 20, 0)));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_parse_date);
    RUN_TEST(test_parse_hours);
    RUN_TEST(test_date_after);
    RUN_TEST(test_date_in_range);
    RUN_TEST(test_slot_viewable);
    RUN_TEST(test_slot_bookable);
    RUN_TEST(test_can_cancel);
    return UNITY_END();
}
