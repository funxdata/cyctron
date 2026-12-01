# GitHub #4 linux 平台已有发布产物，但清单缺少 platform-exports，导致 linux 上安装成 Windows exe

- 来源：GitHub issue [#4](https://github.com/funxdata/cyctron/issues/4)
- 状态：closed
- 标签：（无）
- 创建：2026-11-05
- 关闭：2026-11-05
- 同步：2026-12-02

> 本文件是线上 issue 正文的镜像，只读参考；更新状态或补充内容请回到线上 issue。

---

## 现象 / 证据

`cyctron` 1.0.14 的清单只有 Windows 导出，`checksums` 也只有 `cyctron.exe`：

```json
"exports": { "./cyctron.exe": "cyctron.exe" }
```

但分发源上实际存在 linux 产物：

```text
GET https://packages.funxdata.com/core/cyctron/1.0.14/linux/cyctron      → 200
GET https://packages.funxdata.com/core/cyctron/1.0.14/linux/cyctron.exe  → 404
```

在 linux 上执行 `dytes update` 时，cyctron 显示安装成功，但写入 `app/cyctron.exe`
的是 Windows 可执行文件，无法运行：

```text
$ cd app && dytes update
远程版本: 1.0.14
下载: core/cyctron/1.0.14/cyctron.exe -> .../app/cyctron.exe
```

## 复现

```bash
curl -sS -o /dev/null -w '%{http_code}\n' https://packages.funxdata.com/core/cyctron/1.0.14/linux/cyctron
cd app && dytes update
file cyctron.exe   # PE32+ executable (Windows)
```

## 修复判定

- 清单增加 `platform-exports.linux`，指向已发布的 `linux/cyctron`，并补充对应 `checksums`
- `dytes update` 在 linux 上安装的是 linux 产物，而不是 `cyctron.exe`

## 我们的绕行

暂不在 linux 上运行 cyctron 服务；依赖它的 `setup.ts` 重建流程无法在本机使用。

---

发现环境：Linux x86_64，`dytes 0.1.11`，项目 `train_chat_plugin`（`cd app && dytes update` 两次复现，curl 核对分发源）。
