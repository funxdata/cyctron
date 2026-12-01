# 开发指南

## 1. 代码结构

```
src/
  main.c            启动、命令行、主循环
  handler.c         总路由（OPTIONS/WS/SSE/API/插件/static）
  handler_libary.c  插件调用
  plugin_path.c     插件路径解析（仅 libary）
  handler_static.c  静态文件
  handler_ws.c      WebSocket 命令
  handler_sse.c     SSE
  calldyn.c         dlopen + libffi
  event_pusher.c    WS/NNG 事件
  realtime.c        任务表与任务 NNG
include/            对外头文件
examples/           Rust 插件示例
tests/              C 测试
ts/                 Deno 测试与客户端示例
docs/               系统文档（本目录）
```

## 2. 新增一个 HTTP 路由

1. 在 `include/server.h`（或新建头文件）声明处理函数。
2. 在 `src/handler.c` 的 `MG_EV_HTTP_MSG` 中加分支，注意顺序：
   - OPTIONS → WebSocket → SSE → 插件探测 → 静态 → 插件兜底
3. 在 `CMakeLists.txt` 的 `CORE_SOURCES` 中加入新源文件。
4. 补充测试（C 或 TS）与文档。

示例：

```c
if (hm->uri.len == 5 && strncmp(hm->uri.buf, "/ping", 5) == 0) {
    mg_http_reply(c, 200,
        "Content-Type: application/json\r\n"
        "Access-Control-Allow-Origin: *\r\n",
        "{\"pong\":true}");
    return;
}
```

## 3. 新增一个插件

> 插件统一使用两参数 ABI：`int fn(const char *json_in, char *json_out)`。
> 宿主输出缓冲固定 1 MB，HTTP 响应应保持小体积；示例与借用说明见
> [examples/README.md](../examples/README.md)。

1. 创建 Rust cdylib 工程：

```
examples/my_plugin/
  Cargo.toml
  src/lib.rs
```

```toml
[lib]
crate-type = ["cdylib"]
```

2. 导出 C ABI（两参数）：

```rust
use std::ffi::c_char;

#[no_mangle]
pub extern "C" fn get_test(json_in: *const c_char, json_out: *mut c_char) -> i32 {
    let _ = json_in;
    let out = b"{\"ok\":true}";
    if json_out.is_null() {
        return -1;
    }
    if out.len() >= 1024 * 1024 {
        return -2;
    }
    unsafe {
        std::ptr::copy_nonoverlapping(out.as_ptr(), json_out as *mut u8, out.len());
        *json_out.add(out.len()) = 0;
    }
    0
}
```

3. 编译并拷贝：

```bash
cargo build --release --manifest-path examples/my_plugin/Cargo.toml
cp examples/my_plugin/target/release/my_plugin.dll .dytes/libary/   # Windows（本地测试）
```

运行时从当前目录的 `libary/` 加载；本地测试从 `.dytes/` 启动，因此拷贝到 `.dytes/libary/`。

4. 调用：`GET /my_plugin` → `get_test`（POST/PATCH/UPDATE/PUT/DELETE 同理）。
   服务端按 `<method>_<FFI-Symbol|test>` 查找导出符号。

5. 测试：新增 `tests/test_my_plugin.c`，在 `tests/CMakeLists.txt` 中用
   `if(EXISTS ...)` 注册。

## 4. 新增一个测试

### C

```cmake
add_executable(test_xxx test_xxx.c ../src/calldyn.c ../src/plugin_path.c ../crates/log/src/log.c)
target_include_directories(test_xxx PRIVATE
    ../include ../crates/log/src ${FFI_INCLUDE_DIRS})
target_link_libraries(test_xxx PRIVATE
    ${FFI_LIBRARIES} ${CMAKE_DL_LIBS} ${PLATFORM_LIBS})
add_test(NAME xxx COMMAND test_xxx WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
```

### TS

在 `ts/` 新建脚本，使用 `deno run --allow-net`，输出 PASS/FAIL 并以非 0 退出码表示失败。

## 5. 提交前检查

提交前：

```bash
git diff --check
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

## 6. 代码约定

### 日志

```c
log_info("[SSE] client connected (slot=%d)", slot);
log_warn("[SSE] sse_next failed (rc=%d)", rc);
log_error("[SSE] plugin not found: %s", path);
```

### 错误响应

```c
mg_http_reply(c, 404,
    "Content-Type: application/json\r\n"
    "Access-Control-Allow-Origin: *\r\n",
    "{\"error\":404,\"message\":\"Not Found\"}");
```

### 内存

- `calldyn` 的 `json_out` 仅在返回 0 时由 `malloc` 分配，调用方 `free`；失败时为 `NULL`。
- `mg_json_get_str` 的返回值用 `mg_free`。
- `mg_json_get_tok` 返回原 JSON 的切片，不释放。

### 字符串安全

- URI/路径拼接前做 `..` 检查。
- 拼 JSON 时使用 `event_escape_json` 或 `mg_json_*`。
- 固定缓冲区注意截断与 `\0`。

## 7. 新增依赖

1. 优先使用 `crates/` 下的子模块。
2. 在 `CMakeLists.txt` 中加入 include 与 link。
3. Windows 需要静态库时放入 `crates/<name>` 并加入忽略规则。
4. 更新 `docs/build.md`。
