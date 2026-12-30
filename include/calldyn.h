// include/calldyn.h
#ifndef CALLDYN_H
#define CALLDYN_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * 使用 libffi 调用动态库函数（插件两参数 ABI）。
 *
 * 插件导出：
 *   int fn(const char *json_in, char *json_out);
 *
 * - 宿主分配固定 1 MB 输出缓冲区（PLUGIN_JSON_BUF_SIZE）；
 * - 插件写入以 '\0' 结尾的 UTF-8 JSON，返回 0 表示成功；
 * - 输出不足时插件按各库约定返回 -2，宿主将失败上抛（HTTP 404）；
 * - 宿主返回 0 时 *json_out 由调用者 free；失败时 *json_out 保持 NULL。
 *
 * @param ffi_path   动态库路径
 * @param func_name  导出函数名（<method>_<symbol>）
 * @param json_in    输入 JSON，可为 NULL
 * @param json_out   输出 JSON
 * @return 0 成功，负数失败
 */
int call_local_dyn_libffi(const char *ffi_path, const char *func_name, 
                          const char *json_in, char **json_out);

/**
 * 调用 NNG 动态库的 process_init 函数
 * @param lib_name   库名（如 "soket_demo"、"libsoket_demo.so"、"libsoket_demo.alib"）
 * @param json_in    输入 JSON
 * @param json_out   输出 JSON（需要调用者 free）
 * @return 0 成功，负数失败
 */
int call_local_dyn_socklibffi(const char *lib_name, const char *json_in, char **json_out);

/** 事件推送回调（实现为 `cyctron_push_event`，由 main 在启动时注册）。 */
typedef void (*calldyn_event_push_t)(const char *topic, const char *json);
void calldyn_set_event_push(calldyn_event_push_t fn);

#ifdef __cplusplus
}
#endif

#endif // CALLDYN_H
