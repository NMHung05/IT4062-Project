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

/* Phần đầu của mọi trang. refresh khác 0 thì trang tự tải lại mỗi 5 giây. */
static void page_begin(char **out, int refresh)
{
    append(out, "<!DOCTYPE html><html lang=\"vi\"><head><meta charset=\"utf-8\">");
    if (refresh)
        append(out, "<meta http-equiv=\"refresh\" content=\"5\">");
    append(out, "<meta name=\"viewport\" content=\"width=device-width\">"
                "<title>Đặt chỗ thư viện</title><style>"
                "body{font-family:sans-serif;max-width:800px;margin:20px auto;padding:0 10px}"
                "form{margin:10px 0}input{display:block;margin:6px 0;padding:6px}"
                ".msg{background:#ffeeba;padding:8px}"
                ".grid{display:grid;grid-template-columns:repeat(5,1fr);gap:8px}"
                ".grid div,.grid button{padding:10px 4px;text-align:center;border-radius:4px;border:0;font:inherit}"
                ".grid button{cursor:pointer}.hold{border:2px solid #e0a800;padding:10px}.hold form{display:inline}"
                ".FREE{background:#b7e4c7}.HELD{background:#ffe08a}"
                ".BOOKED{background:#f5b5b5}.LOCKED{background:#ccc}"
                "td,th{padding:6px 14px;border-bottom:1px solid #ccc;text-align:left}td form{margin:0}label input{display:inline}"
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
    page_begin(out, 0);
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

/* Lời chào, nút đăng xuất và liên kết giữa các trang. */
static void add_menu(char **out, const char *profile)
{
    /* 100 <user> <số lượt đặt> <họ tên> */
    char fullname[128];
    rest_of_line(profile, 3, fullname, sizeof(fullname));
    append(out, "<form method=\"POST\" action=\"/logout\">Xin chào, <b>");
    append_escaped(out, fullname);
    append(out, "</b> <button>Đăng xuất</button></form>"
                "<p><a href=\"/seats\">Chọn chỗ</a> | <a href=\"/bookings\">Chỗ của tôi</a> | <a href=\"/account\">Tài khoản</a></p>");
}

/* Form chọn khu, ngày, giờ. */
static void add_view_form(char **out, const view_t *v, char days[][11], const char *zones, int refresh)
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
    append(out, "</select> <label><input type=\"checkbox\" name=\"auto\" value=\"1\"");
    append(out, refresh ? " checked> Tự cập nhật</label>" : "> Tự cập nhật</label>");
    append(out, " <button>Xem</button></form>");
}

static void add_hidden(char **out, const char *name, const char *value)
{
    append(out, "<input type=\"hidden\" name=\"");
    append(out, name);
    append(out, "\" value=\"");
    append_escaped(out, value);
    append(out, "\">");
}

/* Lưới chỗ, mỗi ô tô màu theo trạng thái. Cả lưới là một form: bấm ô trống thì gửi
 * tới /hold, ô đã có người thì gửi tới /wait. Đang giữ một chỗ thì không bấm được. */
static void add_seat_grid(char **out, const view_t *v, const char *seats, int can_click)
{
    char id[8], state[16], cell[256];
    append(out, "<form method=\"POST\" action=\"/hold\">");
    add_hidden(out, "zone", v->zone);
    add_hidden(out, "date", v->date);
    add_hidden(out, "from", v->from);
    add_hidden(out, "to", v->to);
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
            const char *action = strcmp(state, "FREE") == 0 ? "/hold" : "/wait";
            if (can_click && strcmp(state, "LOCKED") != 0)
                snprintf(cell, sizeof(cell), "<button class=\"%s\" formaction=\"%s\" name=\"seat\" value=\"%s\">"
                                             "<b>%s</b><br>%s</button>",
                         state, action, id, id, label);
            else
                snprintf(cell, sizeof(cell), "<div class=\"%s\"><b>%s</b><br>%s</div>", state, id, label);
            append(out, cell);
        }
        line = strchr(line + 1, '\n');
    }
    append(out, "</div>");
    if (can_click) {
        append(out, "<p>Bấm ghế xanh để giữ chỗ, bấm ghế vàng hoặc đỏ để vào danh sách chờ ghế đó. "
                    "<button formaction=\"/wait\" name=\"seat\" value=\"");
        append_escaped(out, v->zone);
        append(out, "\">Chờ ghế bất kỳ trong khu</button></p>");
    }
    append(out, "</form>");
}

/* Khung báo chỗ đang giữ, có nút Xác nhận và Bỏ giữ. */
static void add_hold_box(char **out, const web_hold_t *hold)
{
    char text[256];
    int left = hold->expire - time(NULL);
    snprintf(text, sizeof(text), "Bạn đang giữ chỗ %s, ngày %s, %s-%s giờ. Còn %d giây để xác nhận. ",
             hold->seat, hold->view.date, hold->view.from, hold->view.to, left > 0 ? left : 0);
    append(out, "<div class=\"hold\">");
    append_escaped(out, text);
    append(out, "<form method=\"POST\" action=\"/confirm\"><button>Xác nhận</button></form> "
                "<form method=\"POST\" action=\"/release\"><button>Bỏ giữ</button></form></div>");
}

void page_seats(char **out, const char *profile, const view_t *v, char days[][11], const char *zones,
                const char *seats, const web_hold_t *hold, int refresh, const char *msg)
{
    int holding = hold->id[0] != '\0';
    page_begin(out, holding || refresh); /* đang giữ chỗ thì tự tải lại để đếm ngược */
    add_menu(out, profile);
    add_view_form(out, v, days, zones, refresh);
    page_message(out, msg);
    if (holding)
        add_hold_box(out, hold);
    if (seats[0] != '\0')
        add_seat_grid(out, v, seats, !holding);
    page_end(out);
}

/* Bảng từ một phản hồi nhiều dòng, mỗi từ là một ô. Nếu action khác NULL thì
 * cuối dòng có nút gửi mã (từ đầu tiên) tới action. */
static void add_table(char **out, const char *reply, const char *last_column, const char *action, const char *button)
{
    char text[128], word[5][16];
    const char *line = strchr(reply, '\n');
    if (line == NULL) {
        append(out, "<p>Không có.</p>");
        return;
    }
    append(out, "<table><tr><th>Mã</th><th>Chỗ</th><th>Ngày</th><th>Giờ</th><th>");
    append(out, last_column);
    append(out, "</th></tr>");
    while (line != NULL) {
        rest_of_line(line + 1, 0, text, sizeof(text));
        int n = sscanf(text, "%15s %15s %15s %15s %15s", word[0], word[1], word[2], word[3], word[4]);
        append(out, "<tr>");
        for (int i = 0; i < n; i++) {
            append(out, "<td>");
            if (strcmp(word[i], "DONE") == 0)
                append(out, "Đã xong");
            else if (strcmp(word[i], "CANCELLED") == 0)
                append(out, "Đã hủy");
            else
                append_escaped(out, word[i]);
            append(out, "</td>");
        }
        if (n > 0 && action != NULL) {
            append(out, "<td><form method=\"POST\" action=\"");
            append(out, action);
            append(out, "\"><button name=\"id\" value=\"");
            append_escaped(out, word[0]);
            append(out, "\">");
            append(out, button);
            append(out, "</button></form></td>");
        }
        append(out, "</tr>");
        line = strchr(line + 1, '\n');
    }
    append(out, "</table>");
}

void page_bookings(char **out, const char *profile, const char *bookings, const char *waits,
                   const char *history, const web_hold_t *hold, const char *msg)
{
    int holding = hold->id[0] != '\0';
    int waiting = strchr(waits, '\n') != NULL;
    page_begin(out, holding || waiting); /* đang chờ thì tự tải lại để biết khi có chỗ */
    add_menu(out, profile);
    page_message(out, msg);
    if (holding)
        add_hold_box(out, hold);

    append(out, "<h2>Sắp tới</h2>");
    add_table(out, bookings, "", "/cancel", "Hủy");
    append(out, "<h2>Đang chờ</h2>");
    if (waiting)
        append(out, "<p>Khi có chỗ, hệ thống tự giữ cho bạn 60 giây. Hãy để mở trang này để kịp xác nhận.</p>");
    add_table(out, waits, "Vị trí", "/unwait", "Bỏ chờ");
    append(out, "<h2>Lịch sử</h2>");
    add_table(out, history, "Trạng thái", NULL, NULL);
    page_end(out);
}

void page_account(char **out, const char *profile, const char *msg)
{
    /* 100 <user> <số lượt đặt> <họ tên> */
    char user[32] = "", fullname[128], text[128];
    int count = 0;
    sscanf(profile, "100 %31s %d", user, &count);
    rest_of_line(profile, 3, fullname, sizeof(fullname));
    snprintf(text, sizeof(text), "Tên đăng nhập: %s. Số lượt đã đặt: %d.", user, count);

    page_begin(out, 0);
    add_menu(out, profile);
    page_message(out, msg);
    append(out, "<p>");
    append_escaped(out, text);
    append(out, "</p><h2>Đổi họ tên</h2><form method=\"POST\" action=\"/name\"><input name=\"name\" value=\"");
    append_escaped(out, fullname);
    append(out, "\" required><button>Lưu</button></form>"
                "<h2>Đổi mật khẩu</h2><form method=\"POST\" action=\"/password\">"
                "<input name=\"old\" type=\"password\" placeholder=\"Mật khẩu cũ\" required>"
                "<input name=\"new\" type=\"password\" placeholder=\"Mật khẩu mới (6-32 ký tự)\" required>"
                "<button>Lưu</button></form>");
    page_end(out);
}
