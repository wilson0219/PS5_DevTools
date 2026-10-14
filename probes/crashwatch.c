// Crash watcher test: attach to a process by name as its debugger, let it run,
// and when it faults write what a crash report needs: signal and address, the
// registers, a frame-pointer backtrace, a stack scan, and the executable mappings.
#include "common.h"
#include <errno.h>
#include <signal.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <machine/reg.h>
#include <time.h>
#include <unistd.h>

int ptrace(int request, pid_t pid, caddr_t addr, int data);

static pid_t find_pid(const char *comm)
{
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t size = 0;
    pid_t found = -1;
    if (sysctl(mib, 4, NULL, &size, NULL, 0)) return -1;
    size += 16384;
    char *buf = malloc(size);
    if (buf && !sysctl(mib, 4, buf, &size, NULL, 0))
        for (char *p = buf; p < buf + size;) {
            struct kinfo_proc *ki = (struct kinfo_proc *)p;
            p += ki->ki_structsize;
            if (!strcmp(ki->ki_comm, comm) && ki->ki_pid > getpid()) found = ki->ki_pid;
        }
    free(buf);
    return found;
}

static int peek(pid_t pid, uint64_t addr, uint64_t *out)
{
    struct ptrace_io_desc io = {PIOD_READ_D, (void *)addr, out, 8};
    return ptrace(PT_IO, pid, (caddr_t)&io, 0) == 0 && io.piod_len == 8 ? 0 : -1;
}

typedef struct { uint64_t start, end; char path[160]; } map_t;
static map_t maps[256];
static int nmaps;

static void read_maps(pid_t pid)
{
    struct ptrace_vm_entry e;
    char path[160];
    memset(&e, 0, sizeof e);
    nmaps = 0;
    for (;;) {
        e.pve_path = path;
        e.pve_pathlen = sizeof path;
        path[0] = 0;
        if (ptrace(PT_VM_ENTRY, pid, (caddr_t)&e, 0) != 0) break;
        if ((e.pve_prot & 4) && nmaps < 256) {  // executable
            maps[nmaps].start = e.pve_start;
            maps[nmaps].end = e.pve_end;
            snprintf(maps[nmaps].path, sizeof maps[nmaps].path, "%s", path);
            nmaps++;
        }
    }
}

static const map_t *in_map(uint64_t a)
{
    for (int i = 0; i < nmaps; i++)
        if (a >= maps[i].start && a <= maps[i].end) return &maps[i];
    return NULL;
}

static void frame(int n, uint64_t a)
{
    const map_t *m = in_map(a);
    say("  #%-2d 0x%012lx  %s+0x%lx", n, a, m ? (m->path[0] ? m->path : "(anon exec)") : "?", m ? a - m->start : 0);
}

int main(void)
{
    g_log = fopen("/data/devtools-probe.log", "w");
    say("crashwatch: waiting for the next payload");
    pid_t pid = -1;
    for (int i = 0; i < 600 && pid < 0; i++) { pid = find_pid("payload.elf"); if (pid < 0) usleep(50000); }
    if (pid < 0) { say("no new payload appeared"); return 1; }
    say("found pid %d, authid %016lx", pid, kernel_get_ucred_authid(pid));

    int r = ptrace(PT_ATTACH, pid, 0, 0);
    say("PT_ATTACH as authid %016lx: %d errno %d", kernel_get_ucred_authid(getpid()), r, r ? errno : 0);
    if (r) {
        static const uint8_t caps[16] = {0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff};
        kernel_set_ucred_authid(getpid(), 0x4800000000010003ull);
        kernel_set_ucred_caps(getpid(), caps);
        r = ptrace(PT_ATTACH, pid, 0, 0);
        say("PT_ATTACH elevated: %d errno %d", r, r ? errno : 0);
        if (r) return 1;
    }
    int status;
    waitpid(pid, &status, 0);
    say("attach stop: stopped=%d sig=%d", WIFSTOPPED(status), WIFSTOPPED(status) ? WSTOPSIG(status) : 0);
    uint64_t t0 = time(NULL);
    ptrace(PT_CONTINUE, pid, (caddr_t)1, 0);

    for (;;) {
        if (waitpid(pid, &status, 0) < 0) { say("waitpid errno %d", errno); break; }
        if (WIFEXITED(status)) { say("exited %d", WEXITSTATUS(status)); break; }
        if (WIFSIGNALED(status)) { say("killed by %d", WTERMSIG(status)); break; }
        int sig = WSTOPSIG(status);
        if (sig != SIGSEGV && sig != SIGBUS && sig != SIGILL && sig != SIGFPE && sig != SIGABRT) {
            say("passing signal %d", sig);
            ptrace(PT_CONTINUE, pid, (caddr_t)1, sig);
            continue;
        }
        struct ptrace_lwpinfo li;
        memset(&li, 0, sizeof li);
        ptrace(PT_LWPINFO, pid, (caddr_t)&li, sizeof li);
        struct reg rg;
        ptrace(PT_GETREGS, li.pl_lwpid, (caddr_t)&rg, 0);
        read_maps(pid);
        say("CRASH after %lus: signal %d code %d addr %p thread %d \"%s\"", (unsigned long)(time(NULL) - t0), sig,
            li.pl_siginfo.si_code, li.pl_siginfo.si_addr, li.pl_lwpid, li.pl_tdname);
        say("  rip %016lx rsp %016lx rbp %016lx", rg.r_rip, rg.r_rsp, rg.r_rbp);
        say("  rax %016lx rbx %016lx rcx %016lx rdx %016lx", rg.r_rax, rg.r_rbx, rg.r_rcx, rg.r_rdx);
        say("  rsi %016lx rdi %016lx r8  %016lx r9  %016lx", rg.r_rsi, rg.r_rdi, rg.r_r8, rg.r_r9);
        say("backtrace (frame pointers):");
        frame(0, rg.r_rip);
        uint64_t fp = rg.r_rbp, ret;
        for (int n = 1; n < 32 && fp; n++) {
            uint64_t next;
            if (peek(pid, fp + 8, &ret) || peek(pid, fp, &next) || !ret) break;
            frame(n, ret);
            if (next <= fp) break;
            fp = next;
        }
        say("stack scan (words pointing into code):");
        for (int i = 0, n = 0; i < 512 && n < 16; i++) {
            uint64_t w;
            if (peek(pid, rg.r_rsp + i * 8, &w)) break;
            if (in_map(w)) frame(n++, w);
        }
        say("executable mappings: %d", nmaps);
        for (int i = 0; i < nmaps && i < 40; i++) say("  %012lx-%012lx %s", maps[i].start, maps[i].end, maps[i].path);
        say("detaching with the signal, as the system would see it untraced");
        ptrace(PT_DETACH, pid, (caddr_t)1, sig);
        break;
    }
    say("done");
    return 0;
}
