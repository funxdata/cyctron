# 快速开始：初始化一个 cyctron 项目

本指南面向第一次接入 cyctron 的项目：从空目录开始，构建服务、创建一个能力库插件、
启动并验证接口。完成后你会得到：

```
<项目根目录>/
  cyctron(.exe)          cyctron 可执行文件
  libary/
    hello.dll            你的能力库（Linux 为 hello.so，ARM 为 hello.alib，macOS 为 hello.dylib）
  web/                   可选：静态页面
  cyctron.pid            运行时生成，不入库
```

cyctron 只负责 HTTP / WebSocket / SSE 接入和动态库调用；数据存储、业务逻辑都在
能力库里实现。

## 1. 准备环境

| 依赖 | 用途 |
| --- | --- |
| CMake ≥ 3.28、C11 编译器（GCC / MinGW / Clang / MSVC） | 构建 cyctron |
| libffi | 动态库调用 |
| Rust（推荐）或 C/C++ | 编写能力库 |
| Deno（可选） | 运行 `ts/` 接口测试 |

源码方式初始化子模块：

```bash
git submodule update --init --recursive
```

## 2. 构建 cyctron

```bash
# Linux / macOS
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build

# Windows / MinGW
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
```

产物固定输出到 `.dytes/`：

- Windows：`.dytes/cyctron.exe`
- Linux / macOS：`.dytes/cyctron`

`.dytes/` 是本地测试环境，已被 `.gitignore` 忽略。发布或部署时，把可执行文件与
`libary/`、可选的 `web/` 放在同一个运行目录即可。

## 3. 创建能力库插件

能力库是一个导出 C ABI 函数的动态库。新建 Rust cdylib 工程：

```
my_plugin/
  Cargo.toml
  src/lib.rs
```

```toml
[package]
name = "my_plugin"
version = "0.1.0"
edition = "2021"

[lib]
crate-type = ["cdylib"]
```

`src/lib.rs` 导出两参数 ABI：

```rust
use std::ffi::c_char;

const OUT_BUF_SIZE: usize = 1024 * 1024;

#[no_mangle]
pub extern "C" fn get_test(json_in: *const c_char, json_out: *mut c_char) -> i32 {
    let _ = json_in;
    let out = b"{\"ok\":true,\"message\":\"hello\"}";

    if json_out.is_null() {
        return -1;
    }
    if out.len() >= OUT_BUF_SIZE {
        return -2;
    }
    unsafe {
        std::ptr::copy_nonoverlapping(out.as_ptr(), json_out as *mut u8, out.len());
        *json_out.add(out.len()) = 0;
    }
    0
}
```

约定：

| 项 | 约定 |
| --- | --- |
| 签名 | `int fn(const char *json_in, char *json_out)` |
| 输入 | NUL 结尾的 UTF-8 JSON；无参数时由宿主传 `NULL` |
| 输出 | 宿主分配固定 **1 MB** 缓冲区，插件写入 NUL 结尾 JSON |
| 返回 | `0` 成功；`-1` 空指针；`-2` 超过缓冲区；其它非 0 视为失败 |
| 业务错误 | 返回 `0`，在 JSON 中用 `code` / `msg` 表达 |

## 4. 构建并放置

```bash
cargo build --release --manifest-path my_plugin/Cargo.toml
```

| 平台 | 本地产物 | 放置为 |
| --- | --- | --- |
| Windows | `target/release/my_plugin.dll` | `libary/my_plugin.dll` |
| Linux | `target/release/libmy_plugin.so` | `libary/my_plugin.so` |
| Linux ARM（aarch64 / arm） | `target/release/libmy_plugin.so` | `libary/my_plugin.alib` |
| macOS | `target/release/libmy_plugin.dylib` | `libary/my_plugin.dylib` |

本地测试时放到 `.dytes/libary/`，与服务一起启动：

```bash
mkdir -p .dytes/libary
cp my_plugin/target/release/my_plugin.dll .dytes/libary/
```

`libary/` 已被 `.gitignore` 忽略，构建产物不要提交。

## 5. 启动服务

```bash
cd .dytes
./cyctron.exe start            # Windows
./cyctron start                # Linux / macOS
```

常用参数：

```bash
./cyctron start -port 44944                 # 指定端口
./cyctron start -host 0.0.0.0 -token secret # 局域网访问 + 鉴权
./cyctron start -no-parent-watch            # 后台/服务化运行
./cyctron status
./cyctron stop
```

默认监听 `127.0.0.1:44944` 和 `[::1]:44944`，只接受本机 Host/Origin。
`cyctron.pid` 生成在启动目录，`stop` / `status` 需在同一目录执行。

## 6. 调用插件

HTTP 路由就是库名，导出符号由「HTTP 方法小写 + `FFI-Symbol`」决定：

```bash
# GET /my_plugin -> get_test
curl http://127.0.0.1:44944/my_plugin

# POST /my_plugin + FFI-Symbol: add -> post_add
curl -X POST http://127.0.0.1:44944/my_plugin \
  -H "Content-Type: application/libary" \
  -H "FFI-Symbol: add" \
  -d '{"num1":1,"num2":2}'
```

- 不传 `FFI-Symbol` 时默认后缀为 `test`（即 `get_test` / `post_test`）；
- query string 优先于 body：`?id=2` → `{"id":2}`；
- 成功返回插件输出的 JSON；加载失败、符号不存在、插件返回非 0 统一返回
  `404 {"error":404,"message":"Plugin Not Found"}`。

实时通道：

- SSE：`GET /sse`，默认调用 `libary/sse_demo` 的 `sse_next`；
- WebSocket：`ws://127.0.0.1:44944/soket`，支持 `bind` / `msg` / `status` / `remove` /
  `call`。

详见 [sse.md](./sse.md)、[websocket.md](./websocket.md)。

## 7. 接入检查清单

- [ ] 符号名与 HTTP 方法、`FFI-Symbol` 一致（大小写敏感）；
- [ ] 输出不超过 1 MB；列表接口分页，大字段不要进列表；
- [ ] 输出是 UTF-8、NUL 结尾的 JSON；
- [ ] HTTP 插件调用是同步的，避免长时间阻塞；长任务走 `/sse` 或 `/soket`；
- [ ] 插件名只含 `[A-Za-z0-9_-]`；
- [ ] 需要局域网访问时显式 `-host` 并配置 `-token`；
- [ ] 发布时用 `dytes.json` 描述产物映射（可选，见 [configuration.md](./configuration.md)）。

## 8. 下一步

| 目标 | 文档 |
| --- | --- |
| 了解进程、线程与数据流 | [architecture.md](./architecture.md) |
| 插件协议与 C ABI | [libary.md](./libary.md) |
| HTTP 路由、静态文件、CORS | [http-api.md](./http-api.md) |
| SSE 事件流 | [sse.md](./sse.md) |
| WebSocket 命令 | [websocket.md](./websocket.md) |
| realtime 与 NNG | [realtime-nng.md](./realtime-nng.md) |
| 端口、目录、发布配置 | [configuration.md](./configuration.md) |
| 构建与平台依赖 | [build.md](./build.md) |
| 测试 | [testing.md](./testing.md) |
| 扩展现有仓库 | [development.md](./development.md) |
| 故障排查 | [troubleshooting.md](./troubleshooting.md) |
| 直接借用示例代码 | [examples/README.md](../examples/README.md) |
