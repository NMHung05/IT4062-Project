#include "http.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/select.h>
#include <sys/socket.h>

#define READ_TIMEOUT 10 /* giây */

/* Trỏ tới giá trị của header name, NULL nếu không có. */
static const char *find_header(const char *req, const char *name)
{
    int len = strlen(name);
    const char *line = strstr(req, "\r\n");
    while (line != NULL && strncmp(line, "\r\n\r\n", 4) != 0) {
        line += 2;
        if (strncasecmp(line, name, len) == 0 && line[len] == ':')
            return line + len + 1;
        line = strstr(line, "\r\n");
    }
    return NULL;
}

int read_request(int client, char *buf, int size)
{
    int len = 0;
    while (len < size - 1) {
        /* Không chờ mãi một kết nối mở ra rồi để đó. */
        fd_set fdread;
        FD_ZERO(&fdread);
        FD_SET(client, &fdread);
        struct timeval tv = { READ_TIMEOUT, 0 };
        if (select(client + 1, &fdread, NULL, NULL, &tv) <= 0)
            return -1;
        int n = recv(client, buf + len, size - 1 - len, 0);
        if (n <= 0)
            return -1;
        len += n;
        buf[len] = '\0';

        /* Body của form có thể đến sau header trong một lần recv khác. */
        const char *body = strstr(buf, "\r\n\r\n");
        if (body != NULL) {
            const char *clen = find_header(buf, "Content-Length");
            int need = (clen == NULL) ? 0 : atoi(clen);
            if (len - (body + 4 - buf) >= need)
                return 0;
        }
    }
    return -1;
}

void get_cookie(const char *req, char *out, int size)
{
    int len = 0;
    const char *p = find_header(req, "Cookie");
    if (p != NULL)
        p = strstr(p, "sid=");
    if (p != NULL)
        for (p += 4; *p != '\0' && *p != ';' && *p != '\r' && len < size - 1; p++)
            out[len++] = *p;
    out[len] = '\0';
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

int param_value(const char *params, const char *name, char *out, int size)
{
    const char *p = params;
    int name_len = strlen(name), len = 0;

    while (strncmp(p, name, name_len) != 0 || p[name_len] != '=') {
        p = strchr(p, '&');
        if (p == NULL)
            return -1;
        p++;
    }

    for (p += name_len + 1; *p != '\0' && *p != '&'; p++) {
        int c = (unsigned char)*p;
        if (c == '+') {
            c = ' ';
        } else if (c == '%') {
            int hi = hex_digit(p[1]);
            int lo = (hi == -1) ? -1 : hex_digit(p[2]);
            if (lo == -1)
                return -1;
            c = hi * 16 + lo;
            p += 2;
        }
        /* Chặn ký tự xuống dòng, nếu không người dùng chèn được lệnh khác. */
        if (c < 32 || c == 127 || len == size - 1)
            return -1;
        out[len++] = c;
    }
    out[len] = '\0';
    return len;
}

int form_value(const char *req, const char *name, char *out, int size)
{
    const char *body = strstr(req, "\r\n\r\n");
    if (body == NULL)
        return -1;
    return param_value(body + 4, name, out, size);
}
