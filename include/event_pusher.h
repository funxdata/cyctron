#ifndef EVENT_PUSHER_H
#define EVENT_PUSHER_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

// 全局事件 PUB 的 IPC 地址；main 与 event_pusher 共用，便于启动/退出时清理。
#define CYCTRON_IPC_PATH "/tmp/cyctron.sock"

struct mg_connection;

#ifdef __cplusplus
extern "C" {
#endif

// 初始化和清理
bool event_pusher_init(void);
void event_pusher_cleanup(void);

// 核心推送函数（data 须为合法 JSON 值；非法 data 会被丢弃并记录 WARN）
void event_push(const char *data);
void event_push_with_type(const char *type, const char *data);

// 便捷推送函数
void event_push_message(const char *msg);
void event_push_json(const char *json);

// 将 str 作为 JSON 字符串值推送：{"type":"<type>","data":"<str>"}
void event_push_json_string(const char *type, const char *str);

/* Targeted pushes: send only to the given connection. */
void event_push_to(struct mg_connection *c, const char *data);
void event_push_with_type_to(struct mg_connection *c, const char *type, const char *data);
void event_push_message_to(struct mg_connection *c, const char *msg);
void event_push_json_string_to(struct mg_connection *c, const char *type, const char *str);

// 转义字符串，使其可安全嵌入 JSON 字符串字面量
void event_escape_json(const char *in, char *out, size_t out_size);

// 状态查询
bool event_pusher_has_connection(void);
uint64_t event_pusher_get_push_count(void);

#ifdef __cplusplus
}
#endif

#endif // EVENT_PUSHER_H


