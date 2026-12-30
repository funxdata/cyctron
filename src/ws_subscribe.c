// src/ws_subscribe.c
// WebSocket topic 订阅表与 lib → 前端事件推送。
#include "ws_subscribe.h"
#include "event_format.h"
#include "event_pusher.h"
#include "handler_ws.h"
#include "json_validate.h"
#include "log.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WS_SUB_MAX 256
#define WS_SUB_TOPIC_MAX 160

typedef struct {
    uint64_t conn_id;
    char topic[WS_SUB_TOPIC_MAX];
} ws_sub_t;

static ws_sub_t g_subs[WS_SUB_MAX];
static int g_sub_count = 0;
static pthread_mutex_t g_sub_mutex = PTHREAD_MUTEX_INITIALIZER;

static int topic_is_valid(const char *topic, size_t len) {
    return topic != NULL && len > 0 && len < WS_SUB_TOPIC_MAX;
}

void ws_subscribe_add(uint64_t conn_id, const char *topic, size_t len) {
    if (!topic_is_valid(topic, len)) return;

    pthread_mutex_lock(&g_sub_mutex);
    for (int i = 0; i < g_sub_count; i++) {
        if (g_subs[i].conn_id == conn_id &&
            strlen(g_subs[i].topic) == len &&
            memcmp(g_subs[i].topic, topic, len) == 0) {
            pthread_mutex_unlock(&g_sub_mutex);
            return;
        }
    }
    if (g_sub_count >= WS_SUB_MAX) {
        // 表满：丢弃最旧一条，保持服务可用。
        memmove(&g_subs[0], &g_subs[1], (WS_SUB_MAX - 1) * sizeof(ws_sub_t));
        g_sub_count = WS_SUB_MAX - 1;
    }
    g_subs[g_sub_count].conn_id = conn_id;
    memcpy(g_subs[g_sub_count].topic, topic, len);
    g_subs[g_sub_count].topic[len] = '\0';
    g_sub_count++;
    pthread_mutex_unlock(&g_sub_mutex);
}

void ws_subscribe_remove(uint64_t conn_id, const char *topic, size_t len) {
    if (!topic_is_valid(topic, len)) return;

    pthread_mutex_lock(&g_sub_mutex);
    int out = 0;
    for (int i = 0; i < g_sub_count; i++) {
        int match = g_subs[i].conn_id == conn_id &&
                    strlen(g_subs[i].topic) == len &&
                    memcmp(g_subs[i].topic, topic, len) == 0;
        if (!match) {
            if (out != i) g_subs[out] = g_subs[i];
            out++;
        }
    }
    g_sub_count = out;
    pthread_mutex_unlock(&g_sub_mutex);
}

void ws_subscribe_remove_conn(uint64_t conn_id) {
    pthread_mutex_lock(&g_sub_mutex);
    int out = 0;
    for (int i = 0; i < g_sub_count; i++) {
        if (g_subs[i].conn_id != conn_id) {
            if (out != i) g_subs[out] = g_subs[i];
            out++;
        }
    }
    g_sub_count = out;
    pthread_mutex_unlock(&g_sub_mutex);
}

/** lib 调用的事件推送入口：转发给订阅了 topic 的所有 WS 连接。 */
void cyctron_push_event(const char *topic, const char *json) {
    if (!topic || !*topic || !json || !*json) return;
    if (!json_validate(json, strlen(json))) {
        log_warn("[WS] event payload is not valid JSON for topic %s (dropped)", topic);
        return;
    }

    uint64_t conns[WS_SUB_MAX];
    int conn_count = 0;
    pthread_mutex_lock(&g_sub_mutex);
    for (int i = 0; i < g_sub_count; i++) {
        if (strcmp(g_subs[i].topic, topic) != 0) continue;
        int dup = 0;
        for (int j = 0; j < conn_count; j++) {
            if (conns[j] == g_subs[i].conn_id) {
                dup = 1;
                break;
            }
        }
        if (!dup && conn_count < WS_SUB_MAX) {
            conns[conn_count++] = g_subs[i].conn_id;
        }
    }
    pthread_mutex_unlock(&g_sub_mutex);
    if (conn_count == 0) return;

    char esc_topic[WS_SUB_TOPIC_MAX * 2];
    event_escape_json(topic, esc_topic, sizeof(esc_topic));
    size_t json_len = strlen(json);
    size_t need = strlen(esc_topic) + json_len + 64;
    char *data = (char *)malloc(need);
    if (!data) return;
    snprintf(data, need, "{\"topic\":\"%s\",\"payload\":%s}", esc_topic, json);

    for (int i = 0; i < conn_count; i++) {
        struct mg_connection *c = ws_conn_by_id(conns[i]);
        if (!c) continue;
        event_push_with_type_to(c, "event", data);
    }
    free(data);
}
