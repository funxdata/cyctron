// rust_demo - 两参数插件 ABI 示例
//
// C ABI: int fn(const char *json_in, char *json_out)
// 导出符号为 post_add / post_sub 等，可直接经 HTTP 或 WebSocket call 调用
// （HTTP 方法小写 + FFI-Symbol 即符号名），也适用于宿主进程 dlopen 直连。
pub mod ffi;
pub mod utils;

use ffi::base::*;
