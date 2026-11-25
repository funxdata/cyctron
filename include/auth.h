// include/auth.h
// HTTP/WS 入口校验：Host、Origin 与可选 token。
//
// cyctron 默认只监听 loopback，因此默认只接受本机 Host/Origin；
// 显式绑定到其它地址时（-host 0.0.0.0），Host 校验放宽，但跨站 Origin
// 仍会被拒绝（要求同源或 loopback）。
#ifndef AUTH_H
#define AUTH_H

#include <stddef.h>

struct mg_connection;
struct mg_http_message;

#ifdef __cplusplus
extern "C" {
#endif

/**
 * 配置校验策略。
 *
 * @param token         非 NULL 且非空时启用 token 鉴权
 * @param loopback_only 1 表示只接受 loopback 的 Host/Origin
 */
void auth_configure(const char *token, int loopback_only);

/**
 * 检查一个 HTTP 请求（含 WebSocket 升级）。拒绝时已发送 403/401 响应。
 *
 * @return 1 允许继续处理；0 已拒绝
 */
int auth_check_http(struct mg_connection *c, struct mg_http_message *hm);

/** 判断 Host 值（可带端口）是否被当前策略允许。 */
int auth_host_allowed(const char *host);

/** 判断 Origin 是否被允许；request_host 为请求的 Host 头（可为 NULL）。 */
int auth_origin_allowed(const char *origin, const char *request_host);

/** 判断提供的 token 是否匹配；未启用 token 时恒为 1。 */
int auth_token_matches(const char *provided);

#ifdef __cplusplus
}
#endif

#endif // AUTH_H
