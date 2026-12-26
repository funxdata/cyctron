# 配置

## 1. 命令行

```bash
cd .dytes
./cyctron.exe help
./cyctron.exe start [-port <port>] [-host <addr>] [-token <token>] \
                    [-parent-pid <pid>] [-no-parent-watch]
./cyctron.exe stop
./cyctron.exe status
./cyctron.exe reload
```

| 命令 | 说明 |
| --- | --- |
| `start` | 启动 HTTP + WebSocket 服务，默认 `127.0.0.1:44944`（并尝试 `[::1]:44944`） |
| `start -port 8080` | 指定端口（1–65535） |
| `start -host 0.0.0.0` | 显式绑定其它地址；非 loopback 时启动日志会告警 |
| `start -token <token>` | 要求 HTTP/WS 携带 token（也可用 `CYCTRON_TOKEN`） |
| `start -parent-pid <pid>` | 监视指定进程，进程退出时 cyctron 自行退出 |
| `start -no-parent-watch` | 关闭父进程监视（后台/服务化场景） |
| `stop` | 读取启动目录的 `cyctron.pid` 并停止服务；Linux/macOS 发 SIGTERM 并等待退出，Windows 调用 TerminateProcess |
| `status` | 读取 `cyctron.pid`，报告 running / not running / stale |
| `reload` | 不支持（当前没有配置文件），返回非 0 |
| `help` | 显示帮助 |

> `cyctron.pid` 在启动目录生成，已加入 `.gitignore`；`stop`/`status` 需要在同一目录执行。
> 启动时会检测 `cyctron.pid` 中的进程；已有实例存活则拒绝启动，失效 pid 与
> `/tmp/cyctron.sock` 会被清理。
> `SIGINT`/`SIGTERM` 会触发主循环退出，并按逆序清理 worker、realtime、NNG 与 mongoose。

## 2. 端口、监听地址与进程生命周期

- 默认 host：`127.0.0.1`，同时监听 `[::1]`（IPv6 不可用时仅告警）
- 默认 port：`44944`
- 修改方式：`start -port <port>`；绑定其它地址用 `start -host <addr>`

进程生命周期：

- 默认监视启动 cyctron 的父进程；父进程退出（包括崩溃被 init 收养）后，cyctron
  在下一次每秒检查时退出并清理端口、pid 与 IPC socket。Linux 额外使用
  `prctl(PR_SET_PDEATHSIG, SIGTERM)` 立即响应。
- 从终端 / nohup / systemd 等场景如果不希望随父进程退出，使用 `-no-parent-watch`。
- `-parent-pid <pid>` 可显式指定要监视的进程（例如由桌面外壳传入自身 PID）。
- 启动前会清理上一次异常退出留下的 `cyctron.pid` 与 `/tmp/cyctron.sock`。
- `/tmp/cyctron.sock` 创建后会被 `chmod 0600`，仅当前用户可连接。

## 3. 目录约定

| 目录 | 用途 | 是否入库 |
| --- | --- | --- |
| `.dytes/` | 本地测试环境（构建产物、`libary`、`web` 夹具、dytes test 目录） | 否 |
| `web/` | 可选静态资源目录 | 否（`.gitignore`） |
| `libary/` | 运行时能力库动态库 | 否 |
| `core/` | soket 插件的兼容目录（优先 `libary/`，找不到时回退） | 否 |
| `docs/` | 系统文档 |
| `build*/` | 构建目录 | 否 |

静态文件规则：

- `/`、`/index.html` → 优先 `web/index.html`，不存在时返回内置首页
- 带后缀或 `/assets/*` → `web/<uri>`，缺失返回 404
- 无后缀页面路由 → 先尝试 libary 插件；非插件且 `Accept: text/html` 时回退首页

## 4. 平台路径（include/global.h）

| 宏 | Windows | Linux | macOS |
| --- | --- | --- | --- |
| `PATH_SEP` | `\` | `/` | `/` |
| `WEB_ROOT` | `.\web` | `./web` | `./web` |
| `LIBARY_DIR` | `.\libary` | `./libary` | `./libary` |
| `FFI_EXT` | `.dll` | `.so`（ARM 为 `.alib`） | `.dylib` |

Linux ARM（aarch64 / arm）在编译期将 `FFI_EXT` 定义为 `.alib`，插件文件需以
`.alib` 后缀部署；Windows / macOS 保持各自的原生扩展名。

## 5. 编译宏

主程序没有集中的 `config.h`；平台路径/扩展名由 `include/global.h` 控制，
请求体上限由 mongoose 默认配置决定。

## 6. 请求准入与 CORS

所有 HTTP/WS 请求在路由前统一校验（`src/auth.c`）：

| 检查 | 规则 |
| --- | --- |
| `Host` | 默认仅允许 `127.0.0.1` / `localhost` / `[::1]`；显式 `-host` 非 loopback 时放宽 |
| `Origin` | 无 Origin、`null`、loopback 源放行；显式绑定局域网时同源放行；其它跨站源返回 403 |
| token | 配置 `-token` / `CYCTRON_TOKEN` 后，要求 `X-Cyctron-Token`、`Authorization: Bearer` 或 `?token=`；缺失/错误返回 401 |

`OPTIONS` 预检只做 Host/Origin 校验，不要求 token。被拒绝时返回 JSON：

```json
{"error":403,"message":"Forbidden Origin"}
{"error":401,"message":"Unauthorized"}
```

通过校验的普通响应仍带：

```
Access-Control-Allow-Origin: *
```

预检允许的方法与头部见 [http-api.md](./http-api.md)。

## 7. 环境变量

| 变量 | 作用 | 使用方 |
| --- | --- | --- |
| `CYCTRON_TOKEN` | 等价于 `start -token <token>` | `src/main.c` |
| `STRESS_REPORT_DIR` | 压力测试结果目录 | `tests/stress_report.h` |

## 8. 日志

- 使用 `crates/log`，默认输出到控制台/stderr。
- 组件前缀：`[Main]`、`[WS]`、`[SSE]`、`[Scheduler]`、`[NNG]`、`[EventPusher]`、`[CALDYN]`。
- Release 构建在 Windows 下使用 `-mwindows`（无控制台），调试时建议使用 Debug 构建。

## 9. 发布配置

`dytes.json`：

```json
{
  "name": "cyctron",
  "version": "1.0.24",
  "description": "local http server",
  "type": "core",
  "platform-exports": {
    "windows_x64": { "./.dytes/cyctron.exe": "cyctron.exe" },
    "linux_x64": { "./.dytes/cyctron": "cyctron.bin" },
    "linux_arm64": { "./.dytes/cyctron": "cyctron.arm" },
    "macos_x64": { "./.dytes/cyctron": "cyctron.app" },
    "macos_arm64": { "./.dytes/cyctron": "cyctron.app" }
  }
}
```

其中 `arm` 表示 Linux ARM64（aarch64），产物后缀固定为 `.arm`；发布到
`core/cyctron/<version>/arm/cyctron.arm`。

发布 workflow `.github/workflows/dytes-release.yml` 在 tag 触发时读取该文件，
按平台构建后调用 `dytes publish`。
