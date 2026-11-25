# GitHub #7 本地服务监听 0.0.0.0:44944，前端 FFI 接口无鉴权，局域网内可直接访问

- 来源：GitHub issue [#7](https://github.com/funxdata/cyctron/issues/7)
- 状态：open
- 标签：bug
- 创建：2026-11-25
- 同步：2026-11-25

> 本文件是线上 issue 正文的镜像，只读参考；更新状态或补充内容请回到线上 issue。

---

## 现象

cyctron 的 HTTP + WS 服务监听在 `0.0.0.0:44944`，而 Piksel 的 README 与 WebView 都按 `127.0.0.1:44944` 使用。

启动日志：

```text
38da69e 3 mongoose.c:4718:mg_listen     1 7 http://0.0.0.0:44944
09:26:48 INFO  ... HTTP + WS server started on http://0.0.0.0:44944
```

实测从局域网地址可以直接访问：

```console
$ curl -s -o /dev/null -w '%{http_code}\n' http://127.0.0.1:44944/
200
$ curl -s -o /dev/null -w '%{http_code}\n' http://192.168.1.229:44944/
200
```

返回的是完整 Piksel 界面（`<title>Piksel</title>`）。前端通过以下方式调用本地能力：

```js
fetch(url, {
  method: "POST",
  headers: { "Content-Type": "application/libary", "FFI-Symbol": symbol },
  body: JSON.stringify(payload)
})
```

没有看到 token、会话或 Origin 校验。

另外 `/tmp/cyctron.sock` 的权限是 `srwxrwxr-x`（775），同机同组用户也可以连接。

## 影响

- 同一局域网（公共 Wi-Fi、办公室网络）内的任何设备都能打开界面并调用本地 FFI 接口；
- 可读取/修改本地数据库、设置、聊天记录等（是否有进一步的接口级鉴权需要确认，但从外部请求已返回 200 且 UI 可加载）；
- 多用户机器上其他用户可以连接本地 socket。

## 建议

- 默认只绑定 `127.0.0.1`（IPv4）和 `::1`（IPv6）；如需局域网访问，使用显式配置项并默认关闭；
- 为 HTTP/WS 增加每次启动生成的随机 token（Piksel 启动时通过环境变量/参数传入，WebView 注入到初始化脚本），或至少做严格的 `Origin`/`Host` 校验；
- 将 `/tmp/cyctron.sock` 放在用户私有目录（如 `$XDG_RUNTIME_DIR/cyctron.sock`）并设为 `0600`；
- 启动时清理残留 socket，并在日志中记录实际监听地址与鉴权状态。

关联：Piksel 侧启动崩溃/孤儿进程问题见 dytescn/Piksel#1。
