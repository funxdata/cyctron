# cyctron 文档

本目录是 cyctron 的系统文档，按“先上手、后模块”的顺序组织。

## 阅读顺序

| 文档 | 内容 |
| --- | --- |
| [getting-started.md](./getting-started.md) | 从零初始化项目：构建、创建插件、启动与验证 |
| [architecture.md](./architecture.md) | 总体架构、线程模型、请求/事件数据流 |
| [libary.md](./libary.md) | 动态库插件协议（libary 路径、URI、FFI-Symbol、C ABI） |
| [http-api.md](./http-api.md) | HTTP 路由、静态文件、CORS 与错误格式 |
| [sse.md](./sse.md) | SSE 事件流端点、事件格式、重连与 `sse_demo` |
| [websocket.md](./websocket.md) | `/soket` WebSocket 协议与命令 |
| [realtime-nng.md](./realtime-nng.md) | realtime 任务调度与 NNG IPC 通道 |
| [configuration.md](./configuration.md) | 端口、目录、平台路径、发布配置 |
| [build.md](./build.md) | 依赖、CMake、Windows/Linux/macOS 构建 |
| [testing.md](./testing.md) | C/TS 测试、插件准备与压力测试 |
| [development.md](./development.md) | 扩展现有仓库：路由、插件、测试与提交检查 |
| [troubleshooting.md](./troubleshooting.md) | 常见问题与排查步骤 |

## 快速索引

- 第一次接入：看 [getting-started.md](./getting-started.md)
- 想跑起来：看 [build.md](./build.md) 的构建步骤，再执行 `cd .dytes && ./cyctron start`
- 想写插件：看 [libary.md](./libary.md) 与 [development.md](./development.md)
- 想借用示例或确认 ABI：看 [examples/README.md](../examples/README.md)
- 想接入事件流：看 [sse.md](./sse.md) 与 [websocket.md](./websocket.md)
- 想调试任务调度：看 [realtime-nng.md](./realtime-nng.md)
- 测试失败/插件加载失败：看 [troubleshooting.md](./troubleshooting.md)

## 文档维护约定

- 新增模块时，在 `docs/` 增加对应文件，并更新本索引与根 `README.md` 的导航。
- 协议字段、错误码、目录约定发生变化时，同步更新对应文档。
- 已知限制用“限制”小节明确标出，避免与实现混淆。
