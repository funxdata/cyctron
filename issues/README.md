# 已知问题索引

## 线上 GitHub issues

镜像自 <https://github.com/funxdata/cyctron/issues>（同步于 2026-12-11，全量 7 条；
#11 已随 1.0.24 修复并关闭；#8 已修复并关闭；#6 已转出到 `dytescn/material_lib#3`；
#9 已转移到 `funxdata/database#3`；#7 仍 open，按计划暂缓。Pull Request 不在镜像范围）。
状态以线上为准，镜像文件只读参考。

| 编号 | 标题 | 状态 | 本地镜像 |
| --- | --- | --- | --- |
| #11 | libary_demo 缺少 process_init，按文档 bind 会失败 | closed | [11-libary-demo-process-init.md](./github/11-libary-demo-process-init.md) |
| #9 | 移动介质（exFAT）上 SQLite 使用 WAL：拔盘/断电易损坏，建议按文件系统切换日志模式 | transferred → [funxdata/database#3](https://github.com/funxdata/database/issues/3) | [9-sqlite-wal-exfat.md](./github/9-sqlite-wal-exfat.md) |
| #8 | 父进程 Piksel 崩溃后 cyctron 不会退出，继续占用 44944 与 /tmp/cyctron.sock | closed | [8-orphan-process-parent-crash.md](./github/8-orphan-process-parent-crash.md) |
| #7 | 本地服务监听 0.0.0.0:44944，前端 FFI 接口无鉴权，局域网内可直接访问 | open（暂缓） | [7-unauthenticated-0.0.0.0-listen.md](./github/7-unauthenticated-0.0.0.0-listen.md) |
| #6 | /material_lib 的 file_search 被解析为 post_material_search，返回 500103 | closed（转出至 [dytescn/material_lib#3](https://github.com/dytescn/material_lib/issues/3)） | [6-material-lib-file-search-symbol.md](./github/6-material-lib-file-search-symbol.md) |
| #5 | 1.0.16 发布未同步分发清单 checksum（期望 684600 / 实际 769968） | closed | [5-manifest-checksum-desync.md](./github/5-manifest-checksum-desync.md) |
| #4 | linux 平台已有发布产物，但清单缺少 platform-exports，导致 linux 上安装成 Windows exe | closed | [4-linux-platform-exports.md](./github/4-linux-platform-exports.md) |

### 本地处理记录（2026-12-11 更新）

| 编号 | 本地状态 | 处理内容 |
| --- | --- | --- |
| #7 | fixed（待发布），暂缓 | 默认仅监听 `127.0.0.1` + `[::1]`；统一 Host/Origin 校验；可选 `-token`；`/tmp/cyctron.sock` chmod `0600`。2026-12-11 确认暂时不发布、不关闭线上 issue |
| #8 | fixed（v1.0.21+，已关闭） | 父进程监视（Linux `PR_SET_PDEATHSIG` + 跨平台轮询）；启动实例检测；stale pid/socket 清理；新增 `status`，`stop` 等待退出。commit `c1d2e9b`，线上已回复并关闭 |
| #6 | 已转出 `dytescn/material_lib#3` | 根因在 material_lib：内部调用 chatllm 的 `post_material_search` 不存在，且本库仍为两参数 ABI。GitHub 不支持跨组织 transfer，故在目标仓库新建 #3 并关闭原 issue（2026-12-11）。同日用 fine-grained token 复测：源仓库写返回 403，transfer 返回 `FORBIDDEN`；即使补权限，GitHub 仍要求同 owner |
| #9 | 已转移 `funxdata/database#3` | cyctron 不打开 SQLite；根因是 database 库无条件设置 `journal_mode=WAL` + `synchronous=NORMAL`，需按文件系统切换。已带修复建议转移（2026-12-11） |
| #11 | fixed（v1.0.24，已关闭） | `examples/libary_demo` 补 `process_init`（no-op 握手）；`bind` 失败事件新增 `error`/`message`，区分 `missing_process_init`、`task_exists`、`library_load_failed` 等；更新 `docs/websocket.md`、`docs/libary.md`、`examples/README.md`。1.0.24 发布后 WS 实测通过，线上已回复并关闭 |

## 本地静态扫描（2026-11-18）

本目录记录对 `main` 分支（2026-11-18）的一次静态代码扫描结果。每条问题独立成文，
包含位置、现象、影响与建议修复方向；修复后请更新本表的状态列。

严重级别：

| 级别 | 含义 |
| --- | --- |
| P0 | 崩溃 / 内存破坏 / 可被远程触发的安全问题 |
| P1 | 功能错误（路由、协议、平台行为不符合预期） |
| P2 | 资源泄漏、并发/健壮性问题、可恢复的异常行为 |
| P3 | 可维护性、死代码、文档与实现漂移 |

状态：`open` / `partial` / `fixed` / `wontfix`。

| 编号 | 级别 | 标题 | 状态 |
| --- | --- | --- | --- |
| [005](./005-client-uuid-path-injection.md) | P0 | 客户端 `uuid` 未校验即拼入 socket 路径与 JSON | open |

## 本轮仓库整理（已处理）

| 事项 | 结果 |
| --- | --- |
| 删除 `.vscode/` | 已 `git rm`（编辑器本地配置不入库） |
| 移除 `.reasonix` | 删除 `.reasonix/`（含此前新增的 skills 目录与本地任务数据），并在 `.gitignore` 忽略；Reasonix 本地数据与技能文件不入库 |
| build 相关内容 | `.gitignore` 合并为单条 `build*/`；`build/`、`build-*/` 全部忽略，任何构建产物都不提交 |
| 移除 `/api/*` | 按 cyctron 定位（HTTP 同步调用、SSE 等待、WebSocket 双向）删除遗留 API 路由，删除 issue 001；健康检查改用 `/` |
| 处理 002 | 插件失败路径补 `free`；`calldyn` 失败时释放缓冲区并置空；缓冲区曾提升到 1 MB（后随 003 回退为 64 KiB）并去掉整块 `memset`，删除 issue 002 |
| 处理 003（ABI v2，已回退） | 2026-12-02 回退为两参数 ABI：HTTP 走 `<method>_<symbol>`，SSE 默认 `sse_next`；宿主缓冲固定 64 KiB，超限返回 `-2`。HTTP 响应保持小体积 |
| 处理 004 | dlopen 缓存全平台使用同一把 `pthread_mutex`；缓存路径改为动态分配，不再截断；缓存满时 `log_warn`，删除 issue 004 |
| 处理 006 | `conn_id` 全链路改为 `uint64_t`；`uint64_t` 的日志/格式化统一用 `%llu` + cast；`event_pusher_get_push_count` 加锁读取，删除 issue 006 |
| 处理 007 | 升级前切换 `c->fn`，由 `MG_EV_WS_OPEN` 统一注册/欢迎；删除 `ws_on_upgrade`；升级失败检查 `c->is_websocket` 并回 426，删除 issue 007 |
| 处理 008 | done 队列上限 256，溢出丢弃并告警；耗时统计毫秒转微秒；执行超过 `timeout_ms` 映射为 `-7`；worker 返回 `-2` busy，删除 issue 008 |
| 处理 009 | SSE `once` 发送后关闭连接并释放槽位；`data` 按行加 `data:` 前缀、`event` 过滤换行；截断输出 `log_warn`，删除 issue 009 |
| 处理 010 | 链表访问统一在 `g_scheduler.mutex` 内，事件发送移到锁外；删除心跳/重启死代码；`rt_start_task` 校验 lib 名，删除 issue 010 |
| 处理 011 | `call_local_dyn_socklibffi` 用 `FFI_EXT` 拼平台扩展名，先走 `plugin_resolve_path`，回退 `./core/`；默认库名改为 `soket_demo`，删除 issue 011 |
| 处理 012 | cyctron 不再读取 `./plugins/`（设计插件调用移至 chatllm）；`plugin_resolve_path` 只查 `libary` 并校验名字，删除 issue 012 |
| 处理 013 | `BUILD_TESTS` 已生效；`CMAKE_SYSTEM_VERSION` 移到 `project()` 之前；CI 文档统一到 `dytes-release.yml`，删除 issue 013 |
| 处理 014 | 删除 `build_ffi_path`、`include/config.h`；`uri.h` 加 include guard；1 MiB 限制统一到 `WS_MAX_MESSAGE_BYTES`，删除 issue 014 |
| 处理 015 | 增加 SIGINT/SIGTERM 与退出清理；`stop` 通过 `cyctron.pid` 终止；`reload` 明确不支持；`-port` 校验 1–65535，删除 issue 015 |
| 处理 016 | 新增 `json_validate`（无分配、深度上限 64）；`call` payload 与 args 做完整 JSON 校验；`event_push_with_type` 非法 data 丢弃并 `log_warn`，删除 issue 016 |
| 处理 017 | 按当前实现更新 README/docs：`.dytes` 产物与启动目录、内置首页、libary 路径、ctest/CI、分支与测试说明，删除 issue 017 |
| 处理 018 | 删除 9 个旧/不匹配测试文件；新增 `json_validate`/`uri_utils` 测试；清理 ctest 注释与测试文档，删除 issue 018 |
| 处理 019 | 静态资源优先、未知路径 404；`web/index.html` 优先；SPA fallback 仅限 `Accept: text/html`，删除 issue 019 |
