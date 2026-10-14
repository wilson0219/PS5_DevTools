// Send SIGSEGV to the running title (the process named eboot.bin): a crash on
// demand, to test the crash reporter from end to end.
#include "common.h"
#include <signal.h>
int main(void)
{
    g_log = fopen("/data/devtools-probe.log", "w");
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t size = 0;
    sysctl(mib, 4, NULL, &size, NULL, 0);
    size += 16384;
    char *buf = malloc(size);
    sysctl(mib, 4, buf, &size, NULL, 0);
    for (char *p = buf; p < buf + size;) {
        struct kinfo_proc *ki = (struct kinfo_proc *)p;
        p += ki->ki_structsize;
        if (!strcmp(ki->ki_comm, "eboot.bin"))
            say("kill(%d, SIGSEGV) = %d", ki->ki_pid, kill(ki->ki_pid, SIGSEGV));
    }
    say("done");
    return 0;
}
