# GitHub #11 libary_demo 缺少 process_init，按文档 bind 会失败

- 来源：GitHub issue [#11](https://github.com/funxdata/cyctron/issues/11)（已随 v1.0.24 修复）
- 状态：closed
- 标签：（无）
- 创建：2026-12-11
- 关闭：2026-12-11
- 同步：2026-12-11

> 本文件是线上 issue 正文的镜像，只读参考；更新状态或补充内容请回到线上 issue。

---

## 现象

按 `docs/websocket.md` 的 bind 流程测试时，`libary_demo` 的 `bind` 始终返回 `failed`：

```json
{"cmd":"bind","uuid":"probe-task","lib":"libary_demo"}
```

回应：

```json
{"type":"realtime","data":{"action":"bind","uuid":"probe-task","status":"failed"}}
```

服务端日志：

```text
[WS] Command: bind
[ffi] dlsym failed: windows error (symbol=process_init)
[EventPusher] WS(to=6): {"type":"realtime","data":{"action":"bind","uuid":"probe-task","status":"failed"}}
```

## 原因

`docs/websocket.md`（§3.1 / §5）说明 bind 会调用插件的 `process_init`，但
`examples/libary_demo` 没有导出 `process_init`；文档示例使用 `soket_demo`，
容易让人误以为 `libary_demo` 也支持 bind。换成 `soket_demo` 后 bind 正常。

## 建议

- 在 `docs/websocket.md` 明确 bind 需要插件导出 `process_init`；
- 或在 `examples/libary_demo` 补一个 no-op `process_init`，便于本地验证；
- 或让 bind 失败时返回更具体的原因（如 “plugin does not export process_init”），
  而不是统一的 `status: "failed"`。

## 验证环境

- cyctron 1.0.23（`dytes install core cyctron@1.0.23` 下载的 Windows 产物）
- Windows 11 / Deno 2.9.8
