// include/ws_subscribe.h
#ifndef WS_SUBSCRIBE_H
#define WS_SUBSCRIBE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * WebSocket 事件订阅表。
 *
 * 客户端发送 `{ "cmd": "subscribe", "uuid": "<topic>" }` 订阅某个主题，
 * 后端库（如 chatllm）通过注入的 `cyctron_push_event(topic, json)` 推送事件，
 * cyctron 以 `{"type":"event","data":{"topic":"<topic>","payload":<json>}}`
 * 形式转发给所有订阅该 topic 的连接。
 */
void ws_subscribe_add(uint64_t conn_id, const char *topic, size_t len);
void ws_subscribe_remove(uint64_t conn_id, const char *topic, size_t len);
void ws_subscribe_remove_conn(uint64_t conn_id);

/** 向订阅了 `topic` 的连接推送事件；`json` 必须是合法 JSON 文本。 */
void cyctron_push_event(const char *topic, const char *json);

#ifdef __cplusplus
}
#endif

#endif // WS_SUBSCRIBE_H
