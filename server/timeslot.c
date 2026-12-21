#include "timeslot.h"

#include <stdio.h>

#include <string.h>

/* Đọc n chữ số, trả về -1 nếu có ký tự khác. */
static int read_digits(const char *s, int n)
{
    int value = 0;
    for (int i = 0; i < n; i++) {
        if (s[i] < '0' || s[i] > '9')
            return -1;
        value = value * 10 + (s[i] - '0');
    }
    return value;
}

int parse_date(const char *s)
{
    if (strlen(s) != 10 || s[4] != '-' || s[7] != '-')
        return 0;
    int y = read_digits(s, 4);
    int m = read_digits(s + 5, 2);
    int d = read_digits(s + 8, 2);
    if (y < 1 || m < 1 || m > 12 || d < 1 || d > 31)
        return 0;
    return y * 10000 + m * 100 + d;
}

void format_date(int date, char *out)
{
    sprintf(out, "%04d-%02d-%02d", date / 10000, date / 100 % 100, date % 100);
}

int parse_hours(const char *s, int *h1, int *h2)
{
    if (strlen(s) != 5 || s[2] != '-')
        return 0;
    *h1 = read_digits(s, 2);
    *h2 = read_digits(s + 3, 2);
    return *h1 != -1 && *h2 != -1;
}

int date_after(time_t now, int i)
{
    struct tm t = *localtime(&now);
    t.tm_mday += i;
    t.tm_hour = 12;
    mktime(&t); /* tự chuyển sang tháng, năm sau nếu cần */
    return (t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday;
}

int date_in_range(int date, time_t now)
{
    for (int i = 0; i < DAYS_AHEAD; i++)
        if (date == date_after(now, i))
            return 1;
    return 0;
}

int slot_viewable(int date, int h1, int h2, time_t now)
{
    return h1 >= OPEN_HOUR && h2 <= CLOSE_HOUR
        && h1 < h2 && h2 - h1 <= MAX_HOURS
        && date_in_range(date, now);
}

int slot_bookable(int date, int h1, int h2, time_t now)
{
    if (!slot_viewable(date, h1, h2, now))
        return 0;
    return date != date_after(now, 0) || h1 > localtime(&now)->tm_hour;
}

int can_cancel(int date, int h1, time_t now)
{
    struct tm t;
    memset(&t, 0, sizeof(t));
    t.tm_year = date / 10000 - 1900;
    t.tm_mon = date / 100 % 100 - 1;
    t.tm_mday = date % 100;
    t.tm_hour = h1;
    t.tm_isdst = -1; /* để mktime tự xác định giờ mùa hè */
    time_t start = mktime(&t);
    return start - now >= CANCEL_MINUTES * 60;
}
