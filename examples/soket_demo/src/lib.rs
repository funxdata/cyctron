// soket_demo - realtime / NNG 任务插件示例
//
// process_init 使用两参数 ABI，由 cyctron 的 WebSocket bind 链路调用；
// 它也用于 SSE 通用模式（GET /sse?lib=soket_demo&symbol=process_init）。
// 插件产物可放 ./libary/（推荐），历史目录 ./core/ 仍作为回退。
pub mod core;
pub mod ffi;
pub mod utils;

pub use ffi::base::*;
