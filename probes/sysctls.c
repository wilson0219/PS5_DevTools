// Which memory sysctls answer on the PS5
#include "common.h"
int main(void)
{
    g_log = fopen("/data/devtools-probe.log", "w");
    static const char *const names[] = {"vm.stats.vm.v_free_count", "vm.stats.vm.v_page_count", "vm.stats.vm.v_inactive_count",
        "vm.stats.vm.v_active_count", "vm.stats.vm.v_wire_count", "hw.physmem", "hw.usermem", "hw.realmem", "vm.kmem_size",
        "hw.pagesize", "vm.stats.vm.v_page_size", "vm.dmem_size", "vm.dmem.free", "kern.dmem"};
    for (unsigned i = 0; i < sizeof names / sizeof *names; i++) {
        uint64_t v = 0;
        size_t len = sizeof v;
        int r = sysctlbyname(names[i], &v, &len, NULL, 0);
        say("%-32s r=%d len=%zu value=%lu", names[i], r, len, len == 4 ? (unsigned long)(uint32_t)v : (unsigned long)v);
    }
    int mib[2] = {CTL_VM, 2 /* VM_TOTAL */};
    struct { int16_t rq, dw, pw, sl, sw; int32_t vm, avm, rm, arm, vmshr, avmshr, rmshr, armshr, free; } t;
    size_t len = sizeof t;
    memset(&t, 0, sizeof t);
    say("vm.vmtotal r=%d len=%zu free pages=%d", sysctl(mib, 2, &t, &len, NULL, 0), len, t.free);
    return 0;
}
