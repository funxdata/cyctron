// include/handler_ws.h
#ifndef HANDLER_WS_H
#define HANDLER_WS_H

#include "mongoose.h"
#include <pthread.h>

#ifdef __cplusplus
extern "C" {
#endif

// 全局WebSocket连接（供 event_pusher 使用）
extern struct mg_connection *g_ws_conn;
extern pthread_mutex_t g_ws_mutex;

// WebSocket 处理函数
void ws_accept_manual(struct mg_connection *c, struct mg_http_message *hm);
void ws_ev_handler(struct mg_connection *c, int ev, void *ev_data);
void ws_drain_call_results(void);
/** 按连接 id 查找仍在线的 WebSocket 连接（用于事件推送）。 */
struct mg_connection *ws_conn_by_id(uint64_t conn_id);

#ifdef __cplusplus
}
#endif

#endif // HANDLER_WS_H
