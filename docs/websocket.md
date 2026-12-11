# WebSocket（/soket）

cyctron 提供一个 WebSocket 端点用于实时任务命令与事件推送。

## 1. 连接

```
ws://<host>:44944/soket
```

握手成功后服务端会发送：

```json
{"type":"system","data":{"status":"online"},"timestamp":...}
{"type":"message","message":"WebSocket client connected","timestamp":...}
```

当前实现只保存一个全局连接（`g_ws_conn`），后连接的客户端会覆盖前一个。

## 2. 文本命令

| 发送 | 响应 |
| --- | --- |
| `ping` | `{"type":"pong","timestamp":"now"}` |
| `status` | `{"type":"system","data":{"status":"running"}}` |
| 非 JSON 文本 | `{"type":"echo","data":{"message":"...","len":N}}` |

## 3. JSON 命令

统一使用 `cmd` 字段：

### 3.1 bind

```json
{"cmd":"bind","uuid":"task-001","lib":"soket_demo"}
```

- `uuid` 必填，任务唯一标识；同一 `uuid` 已存在时返回 `task_exists`。
- `lib` 可选，默认 `soket_demo`；值必须匹配 `[A-Za-z0-9_-]`。
- **`lib` 必须导出 `process_init`（两参数 ABI）**。服务端创建 realtime 任务、
  监听 NNG PUB 后，用下面的输入调用该符号：

  ```json
  {"config":{"uuid":"task-001","nng_url":"ipc:///tmp/cyctron_task-001.sock"}}
  ```

  - `examples/soket_demo` 是完整的 NNG 实时任务示例；
  - `examples/libary_demo` 也导出了 no-op 的 `process_init`，可用于验证 bind 链路；
  - 自己实现的插件如果在 `libary/` 里却看不到该符号，bind 会返回
    `missing_process_init`，而不是只返回笼统的 `failed`。

- 成功事件：

```json
{"type":"realtime","data":{"action":"bind","uuid":"task-001","status":"success"}}
```

- 失败事件（`error` 机器可读，`message` 用于展示）：

```json
{"type":"realtime","data":{"action":"bind","uuid":"task-001","status":"failed",
 "error":"missing_process_init","message":"library does not export process_init"}}
```

| error | 含义 |
| --- | --- |
| `invalid_lib` | `lib` 为空或包含非法字符 |
| `task_exists` | 同一 `uuid` 的任务已存在 |
| `out_of_memory` | 创建任务失败（内存不足） |
| `nng_error` | NNG PUB 打开或 `ipc://` 监听失败 |
| `library_load_failed` | 动态库不存在或依赖加载失败 |
| `missing_process_init` | 动态库未导出 `process_init` |
| `plugin_error` | `process_init` 返回非 0 |
| `invalid_task` | 内部错误（任务指针为空） |

> 旧客户端只读取 `status` 即可；`error` / `message` 是新增字段，向后兼容。

### 3.2 msg

```json
{"cmd":"msg","uuid":"task-001","data":"hello world"}
```

当前实现把消息作为 `msg` 类型事件广播，尚未按 uuid 定向发送。

### 3.3 status

```json
{"cmd":"status"}
```

响应事件包含任务数：

```json
{"type":"realtime","data":{"action":"status","count":1}}
```

### 3.4 remove

```json
{"cmd":"remove","uuid":"task-001"}
```

移除任务、关闭对应 NNG 通道。

### 3.5 call

一次请求 → 一次 FFI 调用，按 `id` 返回结果。适用于 chatllm 等无状态能力库。

```json
{"id":"req-1","cmd":"call","lib":"chatllm","symbol":"post_chat",
 "args":{"prompt":"你好"},"timeout_ms":120000}
```

- `lib`：库名，仅允许 `[A-Za-z0-9_-]`；从 `libary/<lib>.<ext>` 加载。
- `symbol`：插件导出符号，如 `post_chat`；worker 原样调用该符号（两参数 ABI）。
- `args`：必须是完整 JSON 对象或 `null`，原样传给插件；缺省 `{}`。服务端会校验整个 payload 的 JSON 结构。
- `timeout_ms`：超时提示。仍在队列中时超过该值会直接返回 `-7`；插件开始执行后
  无法安全抢占，但执行完成后若耗时超过 `timeout_ms` 也会标记为 `-7`。

成功响应：

```json
{"type":"call","id":"req-1","ok":true,"code":0,
 "lib":"chatllm","symbol":"post_chat","elapsed_ms":578,
 "result":{"code":200,"data":{"content":"..."},"msg":"success"}}
```

调用层失败：

```json
{"type":"call","id":"req-1","ok":false,"code":-5,"error":"Invalid lib or symbol"}
```

| code | 含义 |
| --- | --- |
| 0 | 成功（业务状态看 `result.code`） |
| -1 | 缺少 id / lib / symbol |
| -2 | 库加载、符号查找或调用失败 |
| -4 | 内存分配失败 |
| -5 | lib / symbol 非法 |
| -6 | worker busy（队列满或单连接并发超限） |
| -7 | timeout（排队超时或执行耗时超过 `timeout_ms`） |
| -100 | 参数错误（lib / symbol / args） |

> 插件业务失败（如 `result.code = 400102`）仍是 `ok:true`，调用方需检查 `result.code`。
> `call` 由 worker 线程执行，结果通过主循环回推；同一连接的调用会串行执行。

## 4. 事件格式

服务端推送的主要类型：

| type | data 示例 | 说明 |
| --- | --- | --- |
| `system` | `{"status":"online"}` | 连接状态 |
| `realtime` | `{"action":"bind","uuid":"task-001","status":"success"}` | 任务生命周期 |
| `msg` | `"hello world"` | 消息 |
| `call` | `{"id":"req-1","ok":true,...}` | FFI 调用响应 |
| `echo` | `{"message":"...","len":11}` | 非 JSON 回显 |
| `error` | `{"message":"..."}` | 命令错误 |
| `log` / `iceoryx` / `http_api` | 自定义 | API 推送 |

> 事件 `data` 必须是合法 JSON 值；服务端会校验，非法数据会被丢弃并记录 WARN。

示例：

```json
{"type":"realtime","data":{"action":"bind","uuid":"task-001","status":"success"},"timestamp":1760000000}
```

## 5. 与 realtime/NNG 的关系

- `bind` → `rt_create_task` + `rt_start_task`。
- 每个任务监听 `ipc:///tmp/cyctron_<uuid>.sock`。
- 插件必须导出 `process_init`（两参数 ABI），输入为：

```json
{"config":{"uuid":"task-001","nng_url":"ipc:///tmp/cyctron_task-001.sock"}}
```

- `process_init` 返回 0 表示 bind 成功；非 0 会让 bind 失败，并按上表的
  `error` 回传原因。插件只记录握手、不消费 NNG 消息时，可参考
  `examples/libary_demo` 中的 no-op 实现。
- 任务状态：`IDLE/RUNNING/PAUSED/STOPPED/ERROR`。

详见 [realtime-nng.md](./realtime-nng.md)。

## 6. 客户端示例

```ts
const ws = new WebSocket("ws://127.0.0.1:44944/soket");

ws.onopen = () => {
  ws.send(JSON.stringify({ cmd: "bind", uuid: "task-001", lib: "soket_demo" }));
};

ws.onmessage = (e) => {
  const msg = JSON.parse(e.data);
  console.log(msg.type, msg.data);
};
```

仓库中的示例：

- `ts/socket_init.ts`：连接与发送
- `ts/socket_dyn.ts`：bind/msg/status/remove
- `ts/demo_socket.ts`：交互式测试工具

## 7. 限制与已知问题

- 最多 32 个 WS 连接；全局事件推送到最近一个 `g_ws_conn`。
- 连接关闭只清理该连接的任务（`rt_remove_tasks_by_conn`）。
- `msg` 未定向到具体任务。
- 事件推送使用动态缓冲，无固定 2048 字节上限。
- `call` 由 worker 线程执行，同一连接的调用串行；长调用不会阻塞主循环。
- `rt_run` 保留空实现，心跳/超时循环未启用。
- 断线重连不会自动恢复任务。
