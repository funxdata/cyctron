# GitHub #9 移动介质（exFAT）上 SQLite 使用 WAL：拔盘/断电易损坏，建议按文件系统切换日志模式（已转移）

- 来源：GitHub issue [#9](https://github.com/funxdata/cyctron/issues/9)（已转移至 [funxdata/database#3](https://github.com/funxdata/database/issues/3)）
- 状态：transferred
- 标签：bug
- 创建：2026-11-25
- 同步：2026-12-11

> 本文件是线上 issue 正文的镜像，只读参考；后续跟进请到 funxdata/database#3。

---

## 环境

- cyctron 1.0.18（随 Piksel 1.1.32 安装）
- 安装目录位于移动硬盘：`/media/funx/dytes`，exFAT
- 挂载参数：`rw,nosuid,nodev,relatime,uid=1000,gid=1000,fmask=0022,dmask=0022`

## 现象

数据库使用 WAL 模式，并在安装目录生成共享内存与日志文件：

```console
$ python3 - <<'PY'
import sqlite3
for f in ["database/dialogue.db", "database/info.db"]:
    con = sqlite3.connect("file:%s?mode=ro" % f, uri=True)
    print(f, con.execute("PRAGMA journal_mode").fetchone()[0],
          con.execute("PRAGMA quick_check").fetchone()[0])
PY
database/dialogue.db wal ok
database/info.db wal ok
```

```console
$ ls -l database/
dialogue.db      12288
dialogue.db-shm  32768
dialogue.db-wal      0
info.db          20480
info.db-shm      32768
info.db-wal          0
```

## 风险

SQLite 的 WAL 依赖共享内存（`-shm`）与 POSIX 文件锁。在本地磁盘上没问题，但当前安装在可移动介质（exFAT）上：

- 未安全弹出/直接拔盘、断电、文件系统 `errors=remount-ro` 时，`-wal`/`-shm` 可能与主库不一致；
- 换一台机器挂载、或上一个进程（孤儿 cyctron）仍持有 `-shm` 时，可能出现 `database is locked` 或恢复失败；
- exFAT 没有 POSIX 权限模型，数据库文件对所有本地用户可读写（`fmask=0022` 下为 777），进一步放大了损坏/篡改风险。

本次 `quick_check` 正常，但这是运行中且未发生异常掉电的状态，不代表移动介质上的长期可靠性。

## 建议

- 打开数据库前检测所在文件系统类型（`statfs`：`MSDOS_SUPER_MAGIC`/`EXFAT_SUPER_MAGIC`/`NFS_SUPER_MAGIC`/`SMB_SUPER_MAGIC` 等）；
- 在可移动/网络文件系统上使用 `journal_mode=DELETE`（或 `TRUNCATE`）+ `synchronous=FULL`，在本地 ext4/btrfs 上保留 WAL；
- 将日志模式做成配置项，并在启动日志中打印当前文件系统、日志模式与 `synchronous` 设置；
- 对 `SQLITE_IOERR`/`SQLITE_BUSY` 给出明确提示（例如“安装目录所在磁盘不可写/已拔出”），而不是静默失败；
- 文档提示移动硬盘使用前必须安全弹出。

关联：孤儿 cyctron 进程会继续持有数据库与 `-shm`，见同仓库的另一条 issue。
