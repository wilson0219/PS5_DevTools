#include "common.h"
int main(void)
{
    g_log = fopen("/data/devtools-probe.log", "w");
    say("probe: ps, fw %08x", kernel_get_fw_version());
    list_procs(0);
    say("done");
    fclose(g_log);
    return 0;
}
