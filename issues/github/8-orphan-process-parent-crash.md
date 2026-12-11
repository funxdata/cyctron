# GitHub #8 父进程 Piksel 崩溃后 cyctron 不会退出，继续占用 44944 与 /tmp/cyctron.sock

- 来源：GitHub issue [#8](https://github.com/funxdata/cyctron/issues/8)
- 状态：closed
- 标签：bug
- 创建：2026-11-25
- 关闭：2026-12-11
- 同步：2026-12-11

> 本文件是线上 issue 正文的镜像，只读参考；更新状态或补充内容请回到线上 issue。

---

## 现象

Piksel（桌面外壳）以子进程方式启动 cyctron。当 Piksel 崩溃时，cyctron 不会退出，继续占用端口与 socket，成为孤儿进程。

本次在 Ubuntu 上复现：

```console
$ ./piksel.bin
Program started, pid: 17416
Trying to start: ./cyctron.bin
Exists: true
...
thread 'main' (17416) panicked at .../winit-0.30.13/src/platform_impl/linux/x11/event_processor.rs:1261:47:
Failed to focus input context: XError { description: "GLXBadWindow", ... }
```

崩溃 30 分钟后：

```console
$ ps -p 17431 -o pid,ppid,lstart,cmd=
    PID    PPID                  STARTED CMD
  17431    1548 Wed Nov 25 09:26:48 2026 ./cyctron.bin start

$ ss -ltnp | grep 44944
LISTEN 0 128 0.0.0.0:44944 0.0.0.0:* users:(("cyctron.bin",pid=17431,fd=7))

$ cat run.pid
17416

$ ls -l /tmp/cyctron.sock
srwxrwxr-x ... /tmp/cyctron.sock
```

- `17416`（Piksel）已不存在；
- `17431`（`./cyctron.bin start`）仍存活，父进程被 `systemd --user`（PID 1548）收养；
- `run.pid` 与 `/tmp/cyctron.sock` 均残留。

## 影响

- 下一次启动 Piksel 时，`run.pid` 因 PID 不存在不会阻止启动，但会再拉起一个 cyctron；
- 新 cyctron 绑定 `44944` 会失败（端口已被旧实例占用），而 Piksel 的 `start_cyctron()` 只检查 `spawn()` 是否成功，不检查服务是否真正可用；
- WebView 实际连接到旧版本/旧状态的 cyctron，可能出现数据不一致、版本不匹配、页面异常；
- 旧实例持续监听 `0.0.0.0:44944`，直到手动清理。

## 建议

- Piksel 启动 cyctron 时，在子进程设置 `prctl(PR_SET_PDEATHSIG, SIGTERM)`（Linux），或让 cyctron 监视父进程 PID，父进程退出即自行退出；
- cyctron 启动时检测已有实例（socket / 端口 / pid 文件）：要么复用已有实例并返回其信息，要么明确退出并给出错误；
- 退出时清理 `/tmp/cyctron.sock`（或放到 `$XDG_RUNTIME_DIR`）；
- 增加 `cyctron stop` / `cyctron status`，便于恢复被孤儿占用的实例；
- Piksel 侧在 `spawn` 后做一次健康检查（HTTP 探测），失败时回滚并提示。

关联：Piksel 侧崩溃与清理问题见 dytescn/Piksel#1；Piksel 的 `EXIT_FLAG` 未生效问题已同步到 dytescn/Piksel。
