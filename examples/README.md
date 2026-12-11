# 插件示例与 ABI

`examples/` 下的 Rust cdylib 示例统一使用**两参数插件 ABI**：

```c
int fn(const char *json_in, char *json_out);
```

## 1. ABI 约定

| 项 | 约定 |
| --- | --- |
| 输入 | NUL 结尾的 UTF-8 JSON；无参数时为 `NULL` |
| 输出 | 宿主分配固定 **1 MB** 缓冲区，插件写入以 `\0` 结尾的 JSON |
| 成功 | 返回 `0` |
| 空指针 | 返回 `-1`（未写入） |
| 超缓冲 | 返回 `-2`（未写入；HTTP 层统一返回 404） |
| 业务错误 | 仍返回 `0`，由 JSON 内各库约定的 `code` / `msg` 表示 |

HTTP 响应应保持在 1 MB 以内。大结果请分页，或改用 `/sse`、`/soket` 长连接；
cyctron 不会为单次 HTTP 调用扩容输出缓冲区。

## 2. 符号解析

| 链路 | 服务端使用的符号 | 示例 |
| --- | --- | --- |
| HTTP `/<name>` | `<method 小写>_<FFI-Symbol 或 test>` | `POST /libary_demo` + `FFI-Symbol: add` → `post_add` |
| WebSocket `call` | 请求里的 `symbol` 原样使用 | `symbol: post_chat` → `post_chat` |
| SSE 默认 | `sse_next` | `lib=sse_demo`、`symbol` 缺省 |
| SSE 通用 | `symbol` 原样使用 | `?lib=sys_info&symbol=post_cur_dir` |
| realtime `bind` | `process_init` | 由 WebSocket `bind` 触发 |

插件库路径：`./libary/<name><ext>` → 回退 `./libary/lib<name><ext>`。
名字只允许 `[A-Za-z0-9_-]`。

## 3. 示例对照

| 目录 | 用途 | 导出符号 | 放置位置 | 调用链路 |
| --- | --- | --- | --- | --- |
| `libary_demo` | HTTP 插件模板（CRUD）+ realtime 握手 | `get_test`、`post_test`、`patch_test`、`update_test`、`put_test`、`delete_test`、`process_init` | `libary/` | HTTP / WebSocket `bind` |
| `sse_demo` | SSE 事件源 | `process_init`、`sse_next`、`sse_status`、`sse_reset` | `libary/` | `/sse` |
| `soket_demo` | realtime / NNG 任务插件 | `process_init` | `libary/`（回退 `core/`） | WebSocket `bind` |
| `rust_demo` | 直连 `dlopen` 与 `cargo test` 模板 | `post_add`、`post_sub`、`post_mul`、`post_div`、`post_user`、`post_echo`、`post_health`、`post_batch`、`post_sum`、`post_sleep`、`post_db_*` | 任意（调用方 `dlopen`） | 直连 / HTTP |

## 4. 借用示例时的检查清单

1. **确认输出上限**：保持单次响应小于 1 MB；列表接口分页，大字段不要进列表。
2. **只抄对应模板**：
   - HTTP 插件 → `libary_demo`（固定缓冲、`-2` 超限）；
   - SSE 事件源 → `sse_demo`；
   - realtime 任务 → `soket_demo`（NNG pub/sub）或 `libary_demo`（仅验证
     `bind` 握手，不消费 NNG 消息）；
   - 库间直连 → `rust_demo`。
3. **符号名**：HTTP 是 `<method>_<symbol>`，WebSocket `call` 与 SSE 通用模式原样使用。
4. **不要返回 Rust 类型**：跨边界只用 C 类型；输出必须 NUL 结尾。
5. **线程与阻塞**：HTTP 调用在 mongoose 主线程同步执行；WebSocket `call` 在 worker
   线程执行。长任务应走 `/sse` 或 `/soket`，不要在 HTTP 插件里长时间阻塞。

## 5. 构建与放置

### libary_demo

```bash
cargo build --release --manifest-path examples/libary_demo/Cargo.toml

cp examples/libary_demo/target/release/libary_demo.dll .dytes/libary/       # Windows
cp examples/libary_demo/target/release/liblibary_demo.so .dytes/libary/libary_demo.so  # Linux / macOS
cp examples/libary_demo/target/release/liblibary_demo.so .dytes/libary/libary_demo.alib  # Linux ARM
```

### sse_demo

```bash
cargo build --release --manifest-path examples/sse_demo/Cargo.toml

cp examples/sse_demo/target/release/sse_demo.dll .dytes/libary/             # Windows
cp examples/sse_demo/target/release/libsse_demo.so .dytes/libary/sse_demo.so  # Linux / macOS
cp examples/sse_demo/target/release/libsse_demo.so .dytes/libary/sse_demo.alib  # Linux ARM
```

### soket_demo

```bash
cargo build --release --manifest-path examples/soket_demo/Cargo.toml
# 放到 libary/（推荐）或兼容目录 core/
```

### rust_demo

```bash
cargo build --release --manifest-path examples/rust_demo/Cargo.toml
cargo test --manifest-path examples/rust_demo/Cargo.toml
```

`rust_demo` 同时生成 `cdylib`、`rlib`、`staticlib`；测试直接以 Rust 函数调用，
不经过 cyctron。

## 6. 各示例说明

### libary_demo

- 输入：UTF-8 JSON；query 优先（`?id=2` → `{"id":2}`），否则取请求体。
- 输出：紧凑 JSON，NUL 结尾；超过 1 MB 返回 `-2`。
- 状态保存在进程内 `RwLock<HashMap>`，依赖 cyctron 的 `dlopen` 句柄缓存。
- `process_init`：WebSocket `bind` 的握手入口，接收
  `{"config":{"uuid":"...","nng_url":"ipc://..."}}`，记录配置并返回
  `{"ok":true,"uuid":"...","nng_url":"...","mode":"noop"}`。它不消费 NNG
  消息，只用于验证 bind 链路；完整的实时任务见 `soket_demo`。
- 对应测试：`tests/test_libary.c`、`tests/test_libary_stress.c`、`ts/libary_request.ts`。

### sse_demo

- `sse_next`：输入 `{"after_id":N}`，输出 `{"id":N+1,"event":"tick","data":{...}}`；
- `process_init`：输入 `{"config":{"interval_ms":200,"event":"tick"}}`；
- `sse_status` / `sse_reset`：查询与重置序号。
- 默认 `/sse` 在 cyctron 内固定调用 `sse_next`；自定义 `?lib=&symbol=` 则原样调用。

### soket_demo

- `process_init` 收到 `{"config":{"uuid":"...","nng_url":"ipc://..."}}`；
- 插件用 NNG SUB `dial` 该地址并订阅全部主题；
- 运行时是进程级单例，同一插件无法同时服务多个 uuid。

### rust_demo

- `post_add` 等符号可直接经 HTTP 调用：`POST /rust_demo` + `FFI-Symbol: add`；
- 也可由宿主 `dlopen` 直连，或通过 `cargo test` 直接调用 Rust 函数。
