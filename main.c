// ninebotautocast plus — 加固版守护进程
// 修复点：bundle id/网段/轮询/日志全部参数化；断线复位闩锁 + 超时补拉看门狗；syslog+文件双通道日志。
// 编译：theos（Mac 或手机端 theos 均可），make package 后 dpkg -i 安装。
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <dlfcn.h>
#include <time.h>
#include <syslog.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/socket.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <CoreFoundation/CoreFoundation.h>

#define MAX_NETS 8
#define NET_LEN  16

static char  g_bundle[128] = "com.zyfzsi.ninebotdash";
static char  g_appname[32] = "NinebotDash";
static char  g_nets[MAX_NETS][NET_LEN] = {"192.168.49.", "192.168.169.", "192.168.1."};
static int   g_nnet = 3;
static double g_interval = 3.0;
static int   g_relaunch = 90;          // 秒；0 = 关闭补拉（退回原版一次性行为）
static char  g_logfile[256] = "/var/log/ninebotautocast.log";

static Boolean (*p_SBSLaunchSimple)(CFStringRef, Boolean) = NULL;
static Boolean (*p_SBSLaunchOpts)(CFStringRef, CFDictionaryRef, Boolean) = NULL;

static bool     g_latched = false;      // 本次热点会话是否已触发
static CFAbsoluteTime g_last_launch = 0;

static void logboth(const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    syslog(LOG_INFO, "%s", buf);
    FILE *f = fopen(g_logfile, "a");
    if (f) {
        time_t t = time(NULL);
        struct tm tmv; localtime_r(&t, &tmv);
        char ts[32];
        strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", &tmv);
        fprintf(f, "[%s] %s\n", ts, buf);
        fclose(f);
    }
}

// 任一启用接口的 IPv4 命中配置前缀
static bool onDashboardNet(char *out_ip, size_t ipsz) {
    struct ifaddrs *ifa = NULL;
    if (getifaddrs(&ifa) != 0) return false;
    bool hit = false;
    for (struct ifaddrs *p = ifa; p; p = p->ifa_next) {
        if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET) continue;
        char ip[INET_ADDRSTRLEN] = {0};
        struct sockaddr_in *sin = (struct sockaddr_in *)p->ifa_addr;
        inet_ntop(AF_INET, &sin->sin_addr, ip, sizeof(ip));
        for (int i = 0; i < g_nnet; i++) {
            if (strncmp(ip, g_nets[i], strlen(g_nets[i])) == 0) {
                if (out_ip) snprintf(out_ip, ipsz, "%s(%s)", ip, p->ifa_name);
                hit = true;
                break;
            }
        }
        if (hit) break;
    }
    freeifaddrs(ifa);
    return hit;
}

// 目标 App 进程是否活着（按可执行文件名匹配，root 下 sysctl 全量可见）
static bool appRunning(void) {
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_ALL, 0};
    size_t len = 0;
    if (sysctl(mib, 4, NULL, &len, NULL, 0) != 0) return false;
    struct kinfo_proc *procs = malloc(len);
    if (!procs) return false;
    bool found = false;
    if (sysctl(mib, 4, procs, &len, NULL, 0) == 0) {
        size_t n = len / sizeof(struct kinfo_proc);
        for (size_t i = 0; i < n; i++) {
            if (strcasestr(procs[i].kp_proc.p_comm, g_appname)) { found = true; break; }
        }
    }
    free(procs);
    return found;
}

static void doLaunch(const char *why) {
    CFStringRef bid = CFStringCreateWithCString(kCFAllocatorDefault, g_bundle,
                                                kCFStringEncodingUTF8);
    int r = -1;
    if (p_SBSLaunchOpts) {
        r = p_SBSLaunchOpts(bid, NULL, false) ? 0 : 1;
    } else if (p_SBSLaunchSimple) {
        r = p_SBSLaunchSimple(bid, false) ? 0 : 1;
    }
    logboth("%s -> launching %s, result=%d", why, g_bundle, r);
    if (r != 0)
        logboth("hint: result!=0 通常是 bundle id 不符或签名被杀，核对 App 真实 id 后改 plist --bundle-id");
    CFRelease(bid);
    g_last_launch = CFAbsoluteTimeGetCurrent();
}

static void tick(CFRunLoopTimerRef t, void *ctx) {
    (void)t; (void)ctx;
    char ip[64] = {0};
    bool in = onDashboardNet(ip, sizeof(ip));
    if (in) {
        if (!g_latched) {
            g_latched = true;
            logboth("detected %s -> %s, first trigger", ip, "dashboard subnet");
            doLaunch("first");
        } else if (g_relaunch > 0 &&
                   CFAbsoluteTimeGetCurrent() - g_last_launch >= g_relaunch &&
                   !appRunning()) {
            logboth("watchdog: app not running on %s, re-launch", ip);
            doLaunch("watchdog");
        }
    } else if (g_latched) {
        g_latched = false;
        logboth("left dashboard Wi-Fi, latch re-armed");
    }
}

static void parseArg(const char *a) {
    const char *v;
    if      ((v = strstr(a, "--bundle-id=")) == a) snprintf(g_bundle, sizeof(g_bundle), "%s", v + 12);
    else if ((v = strstr(a, "--app-name="))  == a) snprintf(g_appname, sizeof(g_appname), "%s", v + 11);
    else if ((v = strstr(a, "--nets="))      == a) {
        g_nnet = 0;
        char tmp[NET_LEN * MAX_NETS + 8];
        snprintf(tmp, sizeof(tmp), "%s", v + 7);
        char *tok = strtok(tmp, ",");
        while (tok && g_nnet < MAX_NETS) {
            snprintf(g_nets[g_nnet++], NET_LEN, "%s", tok);
            tok = strtok(NULL, ",");
        }
    }
    else if ((v = strstr(a, "--interval=")) == a) { double d = atof(v + 11); if (d >= 1.0) g_interval = d; }
    else if ((v = strstr(a, "--relaunch=")) == a) { int n = atoi(v + 11); if (n >= 0) g_relaunch = n; }
    else if ((v = strstr(a, "--logfile="))  == a) snprintf(g_logfile, sizeof(g_logfile), "%s", v + 10);
}

int main(int argc, const char **argv) {
    openlog("ninebotautocast", LOG_PID, LOG_DAEMON);
    for (int i = 1; i < argc; i++) parseArg(argv[i]);

    void *sb = dlopen("/System/Library/PrivateFrameworks/SpringBoardServices.framework/SpringBoardServices", RTLD_NOW);
    if (sb) {
        *(void **)&p_SBSLaunchOpts   = dlsym(sb, "SBSLaunchApplicationWithIdentifierAndLaunchOptions");
        *(void **)&p_SBSLaunchSimple = dlsym(sb, "SBSLaunchApplicationWithIdentifier");
    }

    char nets[NET_LEN * MAX_NETS + 8] = {0};
    for (int i = 0; i < g_nnet; i++) { strcat(nets, g_nets[i]); if (i + 1 < g_nnet) strcat(nets, ","); }
    logboth("daemon started v1.1.0 bundle=%s app=%s nets=%s interval=%.0fs relaunch=%ds log=%s sbs=%d",
            g_bundle, g_appname, nets, g_interval, g_relaunch, g_logfile, sb ? 1 : 0);
    if (!sb) logboth("FATAL: SpringBoardServices 加载失败，无法拉起 App");

    CFRunLoopTimerRef timer = CFRunLoopTimerCreate(
        kCFAllocatorDefault, CFAbsoluteTimeGetCurrent(), g_interval,
        0, 0, tick, NULL);
    CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopCommonModes);
    CFRunLoopRun();
    return 0;
}
