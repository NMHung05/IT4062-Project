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
                "</style></head><body><h1>Đặt chỗ thư viện</h1>");
}

static void page_end(char **out)
{
    append(out, "</body></html>");
}

void page_login(char **out, const char *msg)
{
    page_begin(out);
    if (msg[0] != '\0') {
        append(out, "<p class=\"msg\">");
        append_escaped(out, msg);
        append(out, "</p>");
    }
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

void page_seats(char **out, const char *fullname)
{
    page_begin(out);
    append(out, "<p>Xin chào, <b>");
    append_escaped(out, fullname);
    append(out, "</b></p>"
                "<form method=\"POST\" action=\"/logout\"><button>Đăng xuất</button></form>");
    page_end(out);
}
