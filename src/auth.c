#include "auth.h"
#include "mongoose.h"

#include <stdio.h>
#include <string.h>

static char g_token[128];
static int g_token_enabled = 0;
static int g_loopback_only = 1;

static int ascii_lower(int ch) {
    return (ch >= 'A' && ch <= 'Z') ? ch + ('a' - 'A') : ch;
}

static int str_ieq(const char *a, const char *b) {
    if (!a || !b) return 0;
    while (*a && *b) {
        if (ascii_lower((unsigned char)*a) != ascii_lower((unsigned char)*b)) return 0;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static int str_iprefix(const char *s, const char *prefix) {
    while (*prefix) {
        if (!*s || ascii_lower((unsigned char)*s) != ascii_lower((unsigned char)*prefix)) {
            return 0;
        }
        s++;
        prefix++;
    }
    return 1;
}

// 从 Host / Origin 值中提取主机名：去掉 scheme、端口与 IPv6 方括号。
// 例："http://127.0.0.1:44944" -> "127.0.0.1"，"[::1]:44944" -> "::1"。
static int extract_host(const char *value, char *out, size_t out_size) {
    if (!value || !out || out_size == 0) return -1;

    const char *p = value;
    const char *scheme = strstr(value, "://");
    if (scheme) p = scheme + 3;

    const char *end;
    if (*p == '[') {
        p++;
        end = strchr(p, ']');
        if (!end) return -1;
    } else {
        end = p;
        while (*end && *end != ':' && *end != '/' && *end != '?' && *end != '#') end++;
    }

    size_t len = (size_t)(end - p);
    if (len == 0 || len >= out_size) return -1;
    memcpy(out, p, len);
    out[len] = '\0';
    return 0;
}

static int host_is_loopback(const char *host) {
    return str_ieq(host, "localhost") ||
           strcmp(host, "127.0.0.1") == 0 ||
           strcmp(host, "::1") == 0;
}

void auth_configure(const char *token, int loopback_only) {
    g_token[0] = '\0';
    g_token_enabled = 0;
    g_loopback_only = loopback_only ? 1 : 0;

    if (token && *token) {
        size_t len = strlen(token);
        if (len >= sizeof(g_token)) len = sizeof(g_token) - 1;
        memcpy(g_token, token, len);
        g_token[len] = '\0';
        g_token_enabled = 1;
    }
}

int auth_host_allowed(const char *host) {
    if (!host || !*host) return 1;  // HTTP/1.0 无 Host，交给 Origin/token 策略

    char name[128];
    if (extract_host(host, name, sizeof(name)) != 0) return 0;
    if (host_is_loopback(name)) return 1;

    // 显式绑定到非 loopback 地址时允许外部 Host（局域网访问由用户主动开启）
    return !g_loopback_only;
}

int auth_origin_allowed(const char *origin, const char *request_host) {
    if (!origin || !*origin) return 1;     // 非浏览器请求
    if (str_ieq(origin, "null")) return 1; // file:// / sandbox / 桌面 WebView

    char name[128];
    if (extract_host(origin, name, sizeof(name)) != 0) return 0;
    if (host_is_loopback(name)) return 1;

    // 显式开放局域网时，允许与 Host 完全一致的 origin（同源页面）
    if (request_host && *request_host) {
        const char *authority = strstr(origin, "://");
        authority = authority ? authority + 3 : origin;
        if (str_ieq(authority, request_host)) return 1;
    }
    return 0;
}

static int token_equal(const char *a, const char *b) {
    size_t la = strlen(a), lb = strlen(b);
    size_t n = la > lb ? la : lb;
    unsigned char diff = (unsigned char)((la ^ lb) & 0xff);
    for (size_t i = 0; i < n; i++) {
        unsigned char ca = i < la ? (unsigned char)a[i] : 0;
        unsigned char cb = i < lb ? (unsigned char)b[i] : 0;
        diff |= (unsigned char)(ca ^ cb);
    }
    return diff == 0;
}

int auth_token_matches(const char *provided) {
    if (!g_token_enabled) return 1;
    if (!provided || !*provided) return 0;
    return token_equal(provided, g_token);
}

// 返回 1 复制成功，0 header 不存在，-1 header 存在但过长（调用方必须拒绝）。
static int header_copy(struct mg_http_message *hm, const char *name,
                       char *buf, size_t size) {
    struct mg_str *v = mg_http_get_header(hm, name);
    if (!v || v->len == 0) return 0;
    if (v->len >= size) return -1;
    memcpy(buf, v->buf, v->len);
    buf[v->len] = '\0';
    return 1;
}

static void reject(struct mg_connection *c, int status, const char *message) {
    mg_http_reply(c, status,
                  "Content-Type: application/json\r\n"
                  "Connection: close\r\n",
                  "{\"error\":%d,\"message\":\"%s\"}", status, message);
}

int auth_check_http(struct mg_connection *c, struct mg_http_message *hm) {
    char host[256] = {0};
    char origin[256] = {0};
    int host_rc = header_copy(hm, "Host", host, sizeof(host));
    int origin_rc = header_copy(hm, "Origin", origin, sizeof(origin));

    if (host_rc < 0) {
        reject(c, 403, "Forbidden Host");
        return 0;
    }
    if (origin_rc < 0) {
        reject(c, 403, "Forbidden Origin");
        return 0;
    }
    if (host[0] && !auth_host_allowed(host)) {
        reject(c, 403, "Forbidden Host");
        return 0;
    }
    if (origin[0] && !auth_origin_allowed(origin, host[0] ? host : NULL)) {
        reject(c, 403, "Forbidden Origin");
        return 0;
    }

    // CORS 预检不携带业务自定义头，也不应该要求 token
    if (hm->method.len == 7 && memcmp(hm->method.buf, "OPTIONS", 7) == 0) return 1;

    if (!g_token_enabled) return 1;

    char provided[256] = {0};
    if (!header_copy(hm, "X-Cyctron-Token", provided, sizeof(provided))) {
        char auth[256];
        provided[0] = '\0';
        if (header_copy(hm, "Authorization", auth, sizeof(auth))) {
            const char prefix[] = "Bearer ";
            size_t plen = sizeof(prefix) - 1;
            if (strlen(auth) > plen && str_iprefix(auth, prefix)) {
                snprintf(provided, sizeof(provided), "%s", auth + plen);
            }
        }
    }
    if (!provided[0]) {
        char var[256];
        int n = mg_http_get_var(&hm->query, "token", var, sizeof(var));
        if (n > 0) {
            snprintf(provided, sizeof(provided), "%s", var);
        }
    }

    if (!auth_token_matches(provided)) {
        reject(c, 401, "Unauthorized");
        return 0;
    }
    return 1;
}
