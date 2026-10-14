// Shared bits for the dev-tools probes: a log file the host fetches over FTP.
#pragma once
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <stdlib.h>
#include <ps5/kernel.h>

static FILE *g_log;
static void say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    if (g_log) { vfprintf(g_log, fmt, ap); fputc('\n', g_log); fflush(g_log); }
    va_end(ap);
}

typedef struct { uint32_t app_id; uint64_t unknown1; char title_id[14]; char unknown2[0x3c]; } app_info_t;  /* ps5vkctl's layout */
int sceKernelGetAppInfo(pid_t pid, app_info_t *info);

static void list_procs(int only_apps)
{
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t size = 0;
    if (sysctl(mib, 4, NULL, &size, NULL, 0)) { say("sysctl size failed"); return; }
    size += 16 * 1024;
    char *buf = malloc(size);
    if (!buf || sysctl(mib, 4, buf, &size, NULL, 0)) { say("sysctl failed"); free(buf); return; }
    for (char *p = buf; p < buf + size;) {
        struct kinfo_proc *ki = (struct kinfo_proc *)p;
        p += ki->ki_structsize;
        app_info_t ai;
        if (sceKernelGetAppInfo(ki->ki_pid, &ai)) memset(&ai, 0, sizeof ai);
        if (only_apps && !ai.title_id[0]) continue;
        say("proc pid=%d appid=%04x title=%.9s rss=%.0fMiB comm=%s", ki->ki_pid, ai.app_id,
            ai.title_id, ki->ki_rssize * 16384 / 1048576.0, ki->ki_comm);
    }
    free(buf);
}
