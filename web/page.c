#include "page.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void append(char **output, const char *str)
{
    int oldlen = *output == NULL ? 0 : strlen(*output);
    char *tmp = realloc(*output, oldlen + strlen(str) + 1);
    if (tmp == NULL) {
        perror("realloc() failed");
        exit(1);
    }
    strcpy(tmp + oldlen, str);
    *output = tmp;
}

void append_escaped(char **output, const char *str)
{
    char one[2] = "";
    for (; *str != '\0'; str++) {
        if (*str == '<')
            append(output, "&lt;");
        else if (*str == '>')
            append(output, "&gt;");
        else if (*str == '&')
            append(output, "&amp;");
        else if (*str == '"')
            append(output, "&quot;");
        else {
            one[0] = *str;
            append(output, one);
        }
    }
}

/* Phần đầu và cuối chung của mọi trang. */
static void page_begin(char **out)
{
    append(out, "<!DOCTYPE html><html lang=\"vi\"><head><meta charset=\"utf-8\">"
                "<meta name=\"viewport\" content=\"width=device-width\">"
                "<title>Đặt chỗ thư viện</title><style>"
                "body{font-family:sans-serif;max-width:800px;margin:20px auto;padding:0 10px}"
                "form{margin:10px 0}input{display:block;margin:6px 0;padding:6px}"
                ".msg{background:#ffeeba;padding:8px}"
                ".grid{display:grid;grid-template-columns:repeat(5,1fr);gap:8px}"
                ".grid div{padding:10px 4px;text-align:center;border-radius:4px}"
                ".FREE{background:#b7e4c7}.HELD{background:#ffe08a}"
                ".BOOKED{background:#f5b5b5}.LOCKED{background:#ccc}"
                "</style></head><body><h1>Đặt chỗ thư viện</h1>");
}

static void page_end(char **out)
{
    append(out, "</body></html>");
}

static void page_message(char **out, const char *msg)
{
    if (msg[0] != '\0') {
        append(out, "<p class=\"msg\">");
        append_escaped(out, msg);
        append(out, "</p>");
    }
}

void page_login(char **out, const char *msg)
{
    page_begin(out);
    page_message(out, msg);
    append(out, "<h2>Đăng nhập</h2>"
                "<form method=\"POST\" action=\"/login\">"
                "<input name=\"user\" placeholder=\"Tên đăng nhập\" required>"
                "<input name=\"pass\" type=\"password\" placeholder=\"Mật khẩu\" required>"
                "<button>Đăng nhập</button></form>"
                "<h2>Đăng ký</h2>"
                "<form method=\"POST\" action=\"/register\">"
                "<input name=\"user\" placeholder=\"Tên đăng nhập (4-20 chữ, số)\" required>"
                "<input name=\"pass\" type=\"password\" placeholder=\"Mật khẩu (6-32 ký tự)\" required>"
                "<input name=\"name\" placeholder=\"Họ tên\" required>"
                "<button>Đăng ký</button></form>");
    page_end(out);
}

/* Một dòng của danh sách chọn, selected khác 0 nếu đang được chọn. */
static void add_option(char **out, const char *value, const char *label, int selected)
{
    append(out, "<option value=\"");
    append_escaped(out, value);
    append(out, selected ? "\" selected>" : "\">");
    append_escaped(out, label);
    append(out, "</option>");
}

static void add_hours(char **out, int first, int last, const char *current)
{
    char value[8], label[16];
    for (int h = first; h <= last; h++) {
        snprintf(value, sizeof(value), "%02d", h);
        snprintf(label, sizeof(label), "%d giờ", h);
        add_option(out, value, label, strcmp(value, current) == 0);
    }
}

/* Bỏ qua n từ đầu dòng rồi chép phần còn lại của dòng (có thể chứa dấu cách) vào out. */
static void rest_of_line(const char *line, int n, char *out, int size)
{
    int len = 0;
    while (n > 0 && *line != '\0' && *line != '\n') {
        if (*line == ' ')
            n--;
        line++;
    }
    while (*line != '\0' && *line != '\n' && len < size - 1)
        out[len++] = *line++;
    out[len] = '\0';
}

/* Form chọn khu, ngày, giờ. */
static void add_view_form(char **out, const view_t *v, char days[][11], const char *zones)
{
    char id[2], desc[256], label[300];
    append(out, "<form action=\"/seats\">Khu <select name=\"zone\">");
    /* Sau dòng đầu "110 <n>", mỗi dòng là <khu> <số chỗ> <mô tả> */
    const char *line = strchr(zones, '\n');
    while (line != NULL) {
        if (sscanf(line + 1, "%1s", id) == 1) {
            rest_of_line(line + 1, 2, desc, sizeof(desc));
            snprintf(label, sizeof(label), "%s - %s", id, desc);
            add_option(out, id, label, strcmp(id, v->zone) == 0);
        }
        line = strchr(line + 1, '\n');
    }
    append(out, "</select> Ngày <select name=\"date\">");
    for (int i = 0; i < DAYS_AHEAD; i++)
        add_option(out, days[i], i == 0 ? "Hôm nay" : days[i], strcmp(days[i], v->date) == 0);
    append(out, "</select> Từ <select name=\"from\">");
    add_hours(out, OPEN_HOUR, CLOSE_HOUR - 1, v->from);
    append(out, "</select> đến <select name=\"to\">");
    add_hours(out, OPEN_HOUR + 1, CLOSE_HOUR, v->to);
    append(out, "</select> <button>Xem</button></form>");
}

/* Lưới chỗ, mỗi ô tô màu theo trạng thái. */
static void add_seat_grid(char **out, const char *seats)
{
    char id[8], state[16], cell[128];
    append(out, "<div class=\"grid\">");
    /* Sau dòng đầu "111 <n>", mỗi dòng là <chỗ> <trạng thái> */
    const char *line = strchr(seats, '\n');
    while (line != NULL) {
        if (sscanf(line + 1, "%7s %15s", id, state) == 2) {
            const char *label = "Trống";
            if (strcmp(state, "HELD") == 0)
                label = "Đang giữ";
            else if (strcmp(state, "BOOKED") == 0)
                label = "Đã đặt";
            else if (strcmp(state, "LOCKED") == 0)
                label = "Khóa";
            snprintf(cell, sizeof(cell), "<div class=\"%s\"><b>%s</b><br>%s</div>", state, id, label);
            append(out, cell);
        }
        line = strchr(line + 1, '\n');
    }
    append(out, "</div>");
}

void page_seats(char **out, const char *profile, const view_t *v, char days[][11],
                const char *zones, const char *seats, const char *msg)
{
    /* 100 <user> <số lượt đặt> <họ tên> */
    char fullname[128];
    rest_of_line(profile, 3, fullname, sizeof(fullname));

    page_begin(out);
    append(out, "<form method=\"POST\" action=\"/logout\">Xin chào, <b>");
    append_escaped(out, fullname);
    append(out, "</b> <button>Đăng xuất</button></form>");
    add_view_form(out, v, days, zones);
    page_message(out, msg);
    if (seats[0] != '\0')
        add_seat_grid(out, seats);
    page_end(out);
}
