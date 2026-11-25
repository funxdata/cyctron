#include "event_pusher.h"
#include "event_format.h"
#include "json_validate.h"
#include "log.h"
#include "mongoose.h"
#include "handler_ws.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <pthread.h>
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif
#include <nng/nng.h>
#include <nng/protocol/pubsub0/pub.h>

static bool g_initialized = false;
static uint64_t g_push_count = 0;
static nng_socket g_nng_sock = NNG_SOCKET_INITIALIZER;
static int g_nng_initialized = 0;

static void nng_init_internal(void) {
    if (g_nng_initialized) return;

    int rv = nng_pub0_open(&g_nng_sock);
    if (rv != 0) {
        log_error("[NNG] nng_pub0_open failed: %s", nng_strerror(rv));
        return;
    }

    const char *ipc_path = "ipc://" CYCTRON_IPC_PATH;
    rv = nng_listen(g_nng_sock, ipc_path, NULL, 0);
    if (rv != 0) {
        log_error("[NNG] nng_listen %s failed: %s", ipc_path, nng_strerror(rv));
        nng_close(g_nng_sock);
        return;
    }

#ifndef _WIN32
    // IPC socket 默认受 umask 影响（常见为 775）；只允许当前用户连接。
    if (chmod(CYCTRON_IPC_PATH, 0600) != 0) {
        log_warn("[NNG] chmod %s 0600 failed: %s", CYCTRON_IPC_PATH, strerror(errno));
    }
#endif

    g_nng_initialized = 1;
    log_info("[NNG] Listening on %s", ipc_path);
}

static void nng_push_internal(const char *data) {
    if (!g_nng_initialized || !data) return;
    
    nng_msg *msg = NULL;
    if (nng_msg_alloc(&msg, 0) != 0) return;
    if (nng_msg_append(msg, data, strlen(data)) != 0) {
        nng_msg_free(msg);
        return;
    }
    nng_sendmsg(g_nng_sock, msg, 0);
}

bool event_pusher_init(void) {
    if (g_initialized) {
        log_warn("[EventPusher] Already initialized");
        return true;
    }
    
    g_initialized = true;
    g_push_count = 0;
    nng_init_internal();
    log_info("[EventPusher] Initialized");
    return true;
}

void event_pusher_cleanup(void) {
    if (!g_initialized) return;
    
    if (g_nng_initialized) {
        nng_close(g_nng_sock);
        g_nng_initialized = 0;
#ifndef _WIN32
        unlink(CYCTRON_IPC_PATH);
#endif
    }
    g_initialized = false;
    pthread_mutex_lock(&g_ws_mutex);
    uint64_t pushes = g_push_count;
    pthread_mutex_unlock(&g_ws_mutex);
    log_info("[EventPusher] Cleaned up (total pushes: %llu)",
             (unsigned long long)pushes);
}

void event_push(const char *data) {
    if (!g_initialized || !data) return;
    
    pthread_mutex_lock(&g_ws_mutex);
    if (g_ws_conn && g_ws_conn->is_websocket) {
        mg_ws_send(g_ws_conn, data, strlen(data), WEBSOCKET_OP_TEXT);
        g_push_count++;
        log_debug("[EventPusher] WS: %s", data);
    }
    pthread_mutex_unlock(&g_ws_mutex);
    
    nng_push_internal(data);
}

void event_push_with_type(const char *type, const char *data) {
    if (!type || !data) return;
    if (!json_validate(data, strlen(data))) {
        log_warn("[EventPusher] invalid JSON data for type '%s', dropped", type);
        return;
    }

    char *buf = NULL;
    if (event_format_with_type(type, data, &buf) == 0 && buf) {
        event_push(buf);
        free(buf);
    }
}

void event_push_message(const char *msg) {
    char *buf = NULL;
    if (event_format_message(msg, &buf) == 0 && buf) {
        event_push(buf);
        free(buf);
    }
}

void event_push_json_string(const char *type, const char *str) {
    char *buf = NULL;
    if (event_format_json_string(type, str, &buf) == 0 && buf) {
        event_push(buf);
        free(buf);
    }
}

void event_push_json(const char *json) {
    if (!json) return;
    event_push(json);
}


void event_push_to(struct mg_connection *c, const char *data) {
    if (!c || !data) return;

    pthread_mutex_lock(&g_ws_mutex);
    if (c->is_websocket) {
        mg_ws_send(c, data, strlen(data), WEBSOCKET_OP_TEXT);
        g_push_count++;
        log_debug("[EventPusher] WS(to=%llu): %s",
                  (unsigned long long)c->id, data);
    }
    pthread_mutex_unlock(&g_ws_mutex);
}

void event_push_with_type_to(struct mg_connection *c, const char *type,
                             const char *data) {
    char *buf = NULL;
    if (event_format_with_type(type, data, &buf) == 0 && buf) {
        event_push_to(c, buf);
        free(buf);
    }
}

void event_push_message_to(struct mg_connection *c, const char *msg) {
    char *buf = NULL;
    if (event_format_message(msg, &buf) == 0 && buf) {
        event_push_to(c, buf);
        free(buf);
    }
}

void event_push_json_string_to(struct mg_connection *c, const char *type,
                               const char *str) {
    char *buf = NULL;
    if (event_format_json_string(type, str, &buf) == 0 && buf) {
        event_push_to(c, buf);
        free(buf);
    }
}

bool event_pusher_has_connection(void) {
    pthread_mutex_lock(&g_ws_mutex);
    bool has = (g_ws_conn && g_ws_conn->is_websocket);
    pthread_mutex_unlock(&g_ws_mutex);
    return has;
}

uint64_t event_pusher_get_push_count(void) {
    pthread_mutex_lock(&g_ws_mutex);
    uint64_t count = g_push_count;
    pthread_mutex_unlock(&g_ws_mutex);
    return count;
}

