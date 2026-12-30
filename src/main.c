#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <errno.h>
#include <ctype.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#include <process.h>
#include <tlhelp32.h>
#else
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif
#endif

#include "log.h"
#include "mongoose.h"
#include "server.h"
#include "event_pusher.h"
#include "handler_ws.h"
#include "ws_worker.h"
#include "realtime.h"
#include "auth.h"
#include "calldyn.h"
#include "ws_subscribe.h"

#define PID_FILE "cyctron.pid"
#define DEFAULT_HOST "127.0.0.1"
#define DEFAULT_PORT "44944"

static volatile sig_atomic_t g_running = 1;

// 父进程监视：父进程退出后 cyctron 自行退出，避免留下孤儿实例。
static long g_parent_pid = 0;
static int g_watch_parent = 0;
static int g_parent_is_ppid = 0;

static void on_signal(int sig) {
    (void)sig;
    g_running = 0;
}

static void print_help(const char *prog) {
    printf("Usage:\n");
    printf("  %s start [options]       Start HTTP + WS server\n", prog);
    printf("    -port <port>           Listen port (default %s)\n", DEFAULT_PORT);
    printf("    -host <addr>           Listen address (default %s)\n", DEFAULT_HOST);
    printf("    -token <token>         Require token on HTTP/WS (or CYCTRON_TOKEN)\n");
    printf("    -parent-pid <pid>      Exit when the given process exits\n");
    printf("    -no-parent-watch       Do not exit when the parent process exits\n");
    printf("  %s stop                   Stop the server (uses %s)\n", prog, PID_FILE);
    printf("  %s status                 Show whether the server is running\n", prog);
    printf("  %s reload                 Reload the server (not supported)\n", prog);
    printf("  %s help                   Show this help\n", prog);
}

static int read_pid_file(long *pid) {
    FILE *fp = fopen(PID_FILE, "r");
    if (!fp) return 0;

    long value = 0;
    int ok = fscanf(fp, "%ld", &value) == 1 && value > 0;
    fclose(fp);
    if (!ok) return 0;

    *pid = value;
    return 1;
}

static int write_pid_file(void) {
    FILE *fp = fopen(PID_FILE, "w");
    if (!fp) return -1;
#ifdef _WIN32
    fprintf(fp, "%ld\n", (long)_getpid());
#else
    fprintf(fp, "%ld\n", (long)getpid());
#endif
    fclose(fp);
    return 0;
}

static int process_alive(long pid) {
    if (pid <= 0) return 0;
#ifdef _WIN32
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid);
    if (!h) return GetLastError() == ERROR_ACCESS_DENIED;
    DWORD code = 0;
    int alive = GetExitCodeProcess(h, &code) && code == STILL_ACTIVE;
    CloseHandle(h);
    return alive;
#else
    if (kill((pid_t)pid, 0) == 0) return 1;
    return errno == EPERM;
#endif
}

static void sleep_ms(int ms) {
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
#endif
}

static void cleanup_ipc_socket(void) {
#ifndef _WIN32
    // NNG 正常关闭会删除 IPC 文件；进程被强杀时可能残留，这里兜底清理。
    unlink(CYCTRON_IPC_PATH);
#endif
}

static void cleanup_stale_files(void) {
    remove(PID_FILE);
    cleanup_ipc_socket();
}

static long detect_parent_pid(void) {
#ifdef _WIN32
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;

    PROCESSENTRY32 pe;
    memset(&pe, 0, sizeof(pe));
    pe.dwSize = sizeof(pe);

    long parent = 0;
    DWORD self = GetCurrentProcessId();
    if (Process32First(snap, &pe)) {
        do {
            if (pe.th32ProcessID == self) {
                parent = (long)pe.th32ParentProcessID;
                break;
            }
        } while (Process32Next(snap, &pe));
    }
    CloseHandle(snap);
    return parent;
#else
    return (long)getppid();
#endif
}

static void setup_parent_watch(long explicit_pid, int disable) {
    if (disable) {
        g_watch_parent = 0;
        log_info("[Main] parent watch disabled");
        return;
    }

    long pid = explicit_pid > 0 ? explicit_pid : detect_parent_pid();
    if (pid <= 1) {
        // 已被 init 收养或无法获取父进程，不启用监视。
        return;
    }

    g_parent_is_ppid =
#ifdef _WIN32
        (pid == detect_parent_pid());
#else
        (pid == (long)getppid());
#endif

#ifndef _WIN32
    if (g_parent_is_ppid) {
#ifdef __linux__
        if (prctl(PR_SET_PDEATHSIG, SIGTERM) != 0) {
            log_warn("[Main] prctl(PR_SET_PDEATHSIG) failed: %s", strerror(errno));
        }
        // 设置 PDEATHSIG 与检查父进程之间存在竞态，父进程可能已经退出。
        if ((long)getppid() != pid) {
            log_warn("[Main] parent already exited during startup");
            g_running = 0;
        }
#endif
    }
#endif

    g_parent_pid = pid;
    g_watch_parent = 1;
    log_info("[Main] watching parent pid=%ld (%s)",
             g_parent_pid, g_parent_is_ppid ? "ppid" : "explicit");
}

static int parent_gone(void) {
    if (!g_watch_parent || g_parent_pid <= 0) return 0;
#ifndef _WIN32
    // 父进程退出后会被 init 收养，getppid() 随之变化。
    if (g_parent_is_ppid && (long)getppid() != g_parent_pid) return 1;
#endif
    return !process_alive(g_parent_pid);
}

static int stop_server(void) {
    long pid = 0;
    if (!read_pid_file(&pid)) {
        log_error("cyctron is not running (missing %s)", PID_FILE);
        cleanup_ipc_socket();
        return 1;
    }

    if (!process_alive(pid)) {
        log_warn("stale %s (pid=%ld not running); cleaning up", PID_FILE, pid);
        cleanup_stale_files();
        return 1;
    }

#ifdef _WIN32
    HANDLE h = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, (DWORD)pid);
    if (!h) {
        log_error("failed to open process %ld (error %lu)",
                  pid, (unsigned long)GetLastError());
        return 1;
    }
    BOOL ok = TerminateProcess(h, 0);
    if (ok) WaitForSingleObject(h, 3000);
    CloseHandle(h);
    if (!ok) {
        log_error("failed to stop process %ld", pid);
        return 1;
    }
#else
    if (kill((pid_t)pid, SIGTERM) != 0) {
        log_error("failed to stop process %ld: %s", pid, strerror(errno));
        return 1;
    }
    for (int i = 0; i < 60 && process_alive(pid); i++) {
        sleep_ms(50);
    }
#endif

    remove(PID_FILE);
    cleanup_ipc_socket();
    if (process_alive(pid)) {
        log_error("process %ld did not exit within timeout", pid);
        return 1;
    }

    log_info("Stopped cyctron (pid=%ld)", pid);
    return 0;
}

static int status_server(void) {
    long pid = 0;
    if (!read_pid_file(&pid)) {
        printf("cyctron: not running\n");
        return 1;
    }
    if (process_alive(pid)) {
        printf("cyctron: running (pid=%ld)\n", pid);
        return 0;
    }
    printf("cyctron: stale pid file (pid=%ld), not running\n", pid);
    return 1;
}

static int is_loopback_host(const char *host) {
    return strcmp(host, "127.0.0.1") == 0 ||
           strcmp(host, "::1") == 0 ||
           strcmp(host, "localhost") == 0;
}

static int host_is_valid(const char *host) {
    size_t len = strlen(host);
    if (len == 0 || len >= 64) return 0;
    for (const char *p = host; *p; p++) {
        unsigned char ch = (unsigned char)*p;
        if (!(isalnum(ch) || ch == '.' || ch == ':' || ch == '-' ||
              ch == '_' || ch == '[' || ch == ']' || ch == '%')) {
            return 0;
        }
    }
    return 1;
}

static void format_url_host(const char *host, char *out, size_t size) {
    if (strchr(host, ':')) {
        snprintf(out, size, "[%s]", host);
    } else {
        snprintf(out, size, "%s", host);
    }
}

static int listen_http(struct mg_mgr *mgr, const char *url) {
    if (mg_http_listen(mgr, url, ev_handler, NULL) == NULL) {
        log_error("failed to listen on %s", url);
        return -1;
    }
    log_info("Listening on %s", url);
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        print_help(argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "help") == 0 || strcmp(argv[1], "-help") == 0) {
        print_help(argv[0]);
        return 0;
    }

    if (strcmp(argv[1], "start") == 0) {
        const char *host = DEFAULT_HOST;
        const char *port = DEFAULT_PORT;
        const char *token = getenv("CYCTRON_TOKEN");
        int host_explicit = 0;
        long parent_pid = 0;
        int no_parent_watch = 0;

        for (int i = 2; i < argc; i++) {
            if (strcmp(argv[i], "-port") == 0) {
                if (i + 1 >= argc) {
                    log_error("-port requires a value");
                    return 1;
                }
                errno = 0;
                char *end = NULL;
                long value = strtol(argv[i + 1], &end, 10);
                if (errno == ERANGE || !end || *end != '\0' ||
                    value < 1 || value > 65535) {
                    log_error("invalid port: %s (expected 1-65535)", argv[i + 1]);
                    return 1;
                }
                port = argv[i + 1];
                i++;
            } else if (strcmp(argv[i], "-host") == 0) {
                if (i + 1 >= argc || !host_is_valid(argv[i + 1])) {
                    log_error("invalid host: %s", i + 1 < argc ? argv[i + 1] : "(missing)");
                    return 1;
                }
                host = argv[i + 1];
                host_explicit = 1;
                i++;
            } else if (strcmp(argv[i], "-token") == 0) {
                if (i + 1 >= argc || !*argv[i + 1]) {
                    log_error("-token requires a non-empty value");
                    return 1;
                }
                token = argv[i + 1];
                i++;
            } else if (strcmp(argv[i], "-parent-pid") == 0) {
                if (i + 1 >= argc) {
                    log_error("-parent-pid requires a value");
                    return 1;
                }
                errno = 0;
                char *end = NULL;
                long value = strtol(argv[i + 1], &end, 10);
                if (errno == ERANGE || !end || *end != '\0' || value <= 0) {
                    log_error("invalid parent pid: %s", argv[i + 1]);
                    return 1;
                }
                parent_pid = value;
                i++;
            } else if (strcmp(argv[i], "-no-parent-watch") == 0) {
                no_parent_watch = 1;
            } else if (strcmp(argv[i], "-help") == 0) {
                print_help(argv[0]);
                return 0;
            } else {
                log_error("unknown option: %s", argv[i]);
                print_help(argv[0]);
                return 1;
            }
        }

        int loopback_only = is_loopback_host(host);

        long existing = 0;
        if (read_pid_file(&existing) && process_alive(existing)) {
            log_error("cyctron is already running (pid=%ld); run `cyctron stop` first",
                      existing);
            return 1;
        }

        // 上一次异常退出可能留下 pid 与 IPC socket，启动前清理。
        remove(PID_FILE);
        cleanup_ipc_socket();

        signal(SIGINT, on_signal);
#ifdef SIGTERM
        signal(SIGTERM, on_signal);
#endif

        setup_parent_watch(parent_pid, no_parent_watch);
        if (!g_running) {
            log_warn("parent exited before startup completed; aborting");
            cleanup_stale_files();
            return 1;
        }

        auth_configure(token, loopback_only);

        // 向 calldyn 注册事件推送回调：加载实现了 `cyctron_set_event_sink` 的库时注入。
        calldyn_set_event_push(cyctron_push_event);

        if (!event_pusher_init()) {
            log_error("failed to initialize event pusher");
            return 1;
        }
        if (ws_worker_init() != 0) {
            log_error("failed to initialize WebSocket worker");
            event_pusher_cleanup();
            return 1;
        }

        struct mg_mgr mgr;
        mg_mgr_init(&mgr);

        char url[160];
        if (!host_explicit) {
            // 默认同时监听 IPv4 与 IPv6 loopback；IPv6 不可用时仅告警。
            snprintf(url, sizeof(url), "http://127.0.0.1:%s", port);
            if (listen_http(&mgr, url) != 0) {
                ws_worker_shutdown();
                event_pusher_cleanup();
                mg_mgr_free(&mgr);
                return 1;
            }
            snprintf(url, sizeof(url), "http://[::1]:%s", port);
            if (listen_http(&mgr, url) != 0) {
                log_warn("IPv6 loopback unavailable; continuing with IPv4 only");
            }
        } else {
            char url_host[80];
            format_url_host(host, url_host, sizeof(url_host));
            snprintf(url, sizeof(url), "http://%s:%s", url_host, port);
            if (listen_http(&mgr, url) != 0) {
                ws_worker_shutdown();
                event_pusher_cleanup();
                mg_mgr_free(&mgr);
                return 1;
            }
        }

        if (write_pid_file() != 0) {
            log_warn("failed to write %s; `stop` command will not work", PID_FILE);
        }

        log_info("HTTP + WS server ready (host=%s, port=%s, token=%s, parent-watch=%s)",
                 host, port, token && *token ? "on" : "off",
                 g_watch_parent ? "on" : "off");
        if (!loopback_only) {
            log_warn("listening on non-loopback address %s; "
                     "plugin/FFI endpoints are reachable from the network", host);
        }

        time_t last_parent_check = time(NULL);
        while (g_running) {
            mg_mgr_poll(&mgr, 50);
            ws_drain_call_results();

            time_t now = time(NULL);
            if (now != last_parent_check) {
                last_parent_check = now;
                if (parent_gone()) {
                    log_info("[Main] parent pid=%ld exited; shutting down", g_parent_pid);
                    g_running = 0;
                }
            }
        }

        log_info("Shutting down...");
        ws_worker_shutdown();
        rt_cleanup(NULL);
        event_pusher_cleanup();
        mg_mgr_free(&mgr);
        remove(PID_FILE);
        cleanup_ipc_socket();
        return 0;
    }

    if (strcmp(argv[1], "stop") == 0) {
        return stop_server();
    }

    if (strcmp(argv[1], "status") == 0) {
        return status_server();
    }

    if (strcmp(argv[1], "reload") == 0) {
        log_error("reload is not supported (no config file); restart the server instead");
        return 1;
    }

    log_error("unknown command: %s", argv[1]);
    print_help(argv[0]);
    return 1;
}
