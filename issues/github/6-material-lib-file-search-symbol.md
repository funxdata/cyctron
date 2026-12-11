# GitHub #6 /material_lib 的 file_search 被解析为 post_material_search，返回 500103

- 来源：GitHub issue [#6](https://github.com/funxdata/cyctron/issues/6)（已转出至 [dytescn/material_lib#3](https://github.com/dytescn/material_lib/issues/3)）
- 状态：closed（not planned）
- 标签：（无）
- 创建：2026-11-09
- 关闭：2026-12-11
- 同步：2026-12-11

> 本文件是线上 issue 正文的镜像，只读参考；后续跟进请到 dytescn/material_lib#3。

---

## 现象

`/material_lib` 调用 `FFI-Symbol: file_search` 时返回：

```json
{"code":500103,"data":{},"msg":"dlsym failed: ./libary/chatllm.so: undefined symbol: post_material_search"}
```

## 证据

- 工具定义 `manager_materil/mcp/material_file_search.json`：`transport.ffiSymbol = "file_search"`；
- `app/libary/material_lib.so` 实际导出的是 `post_file_search`（`nm -D` 可见），
  没有 `post_material_search`；
- 同一端点的 `file_list` 调用正常（`post_file_list`），说明不是 `/material_lib` 整体不可用；
- 错误信息中的库路径是 `./libary/chatllm.so`，不是 `material_lib.so`，疑似端点/符号映射有误。

## 影响

`material_file_search` 这个 MCP 工具无法调用（`manager_materil` 的 24 个工具中唯一失败的一个）；
通过 `POST /material_lib` 或 MCP 客户端调用都会得到 500103。

## 建议

1. 核对 cyctron 对 `/material_lib` 端点的符号解析：`file_search` 应解析为
   `post_file_search`，不应变成 `post_material_search`；
2. 检查是否存在过期的符号别名/前缀兼容表；
3. 统一规则：MCP 工具定义的 `ffiSymbol` 与 cyctron 拼接后的符号应一致，
   并对 dlsym 失败返回可诊断的符号名（当前已包含，建议保留）。

## 复测

```bash
curl -sS -X POST http://127.0.0.1:44944/material_lib \
  -H 'Content-Type: application/libary' -H 'FFI-Symbol: file_search' \
  --data '{"query":"test"}'
# 期望 code=200 或业务错误，而非 500103 dlsym failed
```
