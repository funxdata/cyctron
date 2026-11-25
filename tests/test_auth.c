#include <stdio.h>
#include <string.h>

#include "auth.h"

static int g_failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void test_loopback_hosts(void) {
    auth_configure(NULL, 1);

    CHECK(auth_host_allowed("127.0.0.1"));
    CHECK(auth_host_allowed("127.0.0.1:44944"));
    CHECK(auth_host_allowed("localhost"));
    CHECK(auth_host_allowed("localhost:44944"));
    CHECK(auth_host_allowed("LOCALHOST:44944"));
    CHECK(auth_host_allowed("[::1]:44944"));
    CHECK(auth_host_allowed(""));  // HTTP/1.0 无 Host

    CHECK(!auth_host_allowed("192.168.1.2:44944"));
    CHECK(!auth_host_allowed("evil.example"));
    CHECK(!auth_host_allowed("127.0.0.1.evil.example"));
    CHECK(!auth_host_allowed("[::1"));
}

static void test_origins(void) {
    auth_configure(NULL, 1);

    CHECK(auth_origin_allowed(NULL, "127.0.0.1:44944"));
    CHECK(auth_origin_allowed("", "127.0.0.1:44944"));
    CHECK(auth_origin_allowed("null", "127.0.0.1:44944"));
    CHECK(auth_origin_allowed("http://127.0.0.1:44944", "127.0.0.1:44944"));
    CHECK(auth_origin_allowed("http://localhost:5173", "127.0.0.1:44944"));
    CHECK(auth_origin_allowed("tauri://localhost", "127.0.0.1:44944"));

    CHECK(!auth_origin_allowed("http://evil.example", "127.0.0.1:44944"));
    CHECK(!auth_origin_allowed("http://127.0.0.1.evil.example", "127.0.0.1:44944"));
    CHECK(!auth_origin_allowed("http://", "127.0.0.1:44944"));
}

static void test_explicit_network_bind(void) {
    auth_configure(NULL, 0);

    CHECK(auth_host_allowed("192.168.1.2:44944"));
    CHECK(auth_host_allowed("10.0.0.5"));

    // 同源页面允许；跨站页面仍拒绝
    CHECK(auth_origin_allowed("http://192.168.1.2:44944", "192.168.1.2:44944"));
    CHECK(!auth_origin_allowed("http://evil.example", "192.168.1.2:44944"));
    CHECK(!auth_origin_allowed("http://192.168.1.9:44944", "192.168.1.2:44944"));
}

static void test_tokens(void) {
    auth_configure("s3cret", 1);

    CHECK(auth_token_matches("s3cret"));
    CHECK(!auth_token_matches("nope"));
    CHECK(!auth_token_matches(""));
    CHECK(!auth_token_matches(NULL));

    auth_configure("", 1);
    CHECK(auth_token_matches(NULL));
    CHECK(auth_token_matches("anything"));

    // 超过内部缓冲区的 token 会被截断（127 字节）
    char long_token[512];
    memset(long_token, 'a', sizeof(long_token) - 1);
    long_token[sizeof(long_token) - 1] = '\0';
    auth_configure(long_token, 1);
    char truncated[128];
    memset(truncated, 'a', sizeof(truncated) - 1);
    truncated[sizeof(truncated) - 1] = '\0';
    CHECK(auth_token_matches(truncated));
    CHECK(!auth_token_matches(long_token));
}

int main(void) {
    test_loopback_hosts();
    test_origins();
    test_explicit_network_bind();
    test_tokens();

    if (g_failures != 0) {
        printf("auth tests failed: %d\n", g_failures);
        return 1;
    }
    printf("auth tests passed\n");
    return 0;
}
