# GitHub #5 1.0.16 发布未同步分发清单 checksum（期望 684600 / 实际 769968）

- 来源：GitHub issue [#5](https://github.com/funxdata/cyctron/issues/5)
- 状态：closed
- 标签：（无）
- 创建：2026-11-09
- 关闭：2026-11-16
- 同步：2026-12-02

> 本文件是线上 issue 正文的镜像，只读参考；更新状态或补充内容请回到线上 issue。

---

## 现象

cyctron **1.0.16** 的 linux 产物已发布（`core/cyctron/1.0.16/linux/cyctron`，769968 B），但分发清单 `core/cyctron/dytes.json` 没有同步：

- `version` 已为 1.0.16；
- `checksums` 仍只有 `cyctron.exe`（size 802829），没有 linux 产物条目；
- 校验时使用的期望大小为 **684600**，与实际产物 **769968** 不一致；
- 版本化清单 `core/cyctron/1.0.15/dytes.json`、`core/cyctron/1.0.16/dytes.json` 均 404。

## 影响

`dytes update`（0.1.21）下载 1.0.16 后校验失败，并删除本地 `app/cyctron`，服务无法启动：

```text
安装失败: 校验失败，已删除文件: app/cyctron: 文件大小不匹配（期望 684600，实际 769968）
```

`dytes install core cyctron --version 1.0.15 --force` 同样失败并删除文件。

## 建议

1. 发布流程在生成产物后同步更新 `checksums`（linux / macos 产物的 size 与 sha256）；
2. 生成版本化清单 `core/cyctron/<version>/dytes.json`，与产物一起发布；
3. 发布前用 `dytes publish --dry-run` 或等价校验确认清单与产物一致。

## 本地恢复

从 `https://packages.funxdata.com/core/cyctron/1.0.16/linux/cyctron` 手动下载（769968 B，sha256 `6756b3e2ac6d1c0d18d6ae918e02b9e8bf330f7703149183579d8af5b6ed45d0`）后恢复。

## 关联

- dytes 侧行为（校验失败删除旧二进制）已提 `dytescn/dytes#19`。
