// Which credentials let a payload open an audio port for the user (one the
// system routes to the speakers)? Borrows the authid of processes that make
// sound, opens MAIN and BGM for the foreground user, and beeps only when the
// port reports an output.
#include "common.h"
#include <math.h>
#include <unistd.h>

int sceUserServiceInitialize(void *);
int sceUserServiceGetForegroundUser(int *);
int sceAudioOutInit(void);
int sceAudioOutOpen(int user, int type, int index, unsigned len, unsigned freq, unsigned param);
int sceAudioOutOutput(int handle, const void *buf);
int sceAudioOutClose(int handle);
typedef struct { uint16_t output; uint8_t channel; uint8_t reserved; int16_t volume; uint16_t reroute; uint64_t flag; uint64_t reserved2[2]; } port_state_t;
int sceAudioOutGetPortState(int handle, port_state_t *state);

static pid_t pid_of(const char *comm)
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
            if (!strcmp(ki->ki_comm, comm)) found = ki->ki_pid;
        }
    free(buf);
    return found;
}

static void beep(int port)
{
    static int16_t buf[512];
    static double phase;
    for (int b = 0; b < 75; b++) {
        for (int i = 0; i < 256; i++) {
            int n = b * 256 + i;
            double env = fmin(1.0, fmin(n / 480.0, (75 * 256 - n) / 480.0));
            buf[2 * i] = buf[2 * i + 1] = (int16_t)(12000 * env * sin(phase));
            phase += 2 * M_PI * 880 / 48000;
        }
        sceAudioOutOutput(port, buf);
    }
    sceAudioOutOutput(port, NULL);
}

int main(void)
{
    g_log = fopen("/data/devtools-probe.log", "w");
    static const uint8_t caps[16] = {0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff};
    const uint64_t own = kernel_get_ucred_authid(getpid());
    int user = -1;
    sceUserServiceInitialize(NULL);
    sceUserServiceGetForegroundUser(&user);
    say("AudioOutInit %x", sceAudioOutInit());
    static const char *const donors[] = {"SceShellUI", "SceShellCore", "eboot.bin", "SceRemotePlay", "orbis_audiod.elf"};
    struct { const char *name; uint64_t authid; } tries[8];
    int n = 0;
    tries[n].name = "own"; tries[n++].authid = own;
    tries[n].name = "ps5loop"; tries[n++].authid = 0x4800000000010003ull;
    for (unsigned d = 0; d < sizeof donors / sizeof *donors; d++) {
        pid_t p = pid_of(donors[d]);
        if (p > 0) { tries[n].name = donors[d]; tries[n++].authid = kernel_get_ucred_authid(p); }
    }
    kernel_set_ucred_caps(getpid(), caps);
    for (int t = 0; t < n; t++) {
        kernel_set_ucred_authid(getpid(), tries[t].authid);
        for (int type = 0; type <= 1; type++) {
            int port = sceAudioOutOpen(user, type, 0, 256, 48000, 1);
            port_state_t st;
            memset(&st, 0, sizeof st);
            if (port >= 0) sceAudioOutGetPortState(port, &st);
            say("authid %016lx (%s) type %d: open %x output %u volume %d", tries[t].authid, tries[t].name, type, port,
                st.output, st.volume);
            if (port >= 0 && st.output) { say("  routed: beeping"); beep(port); }
            if (port >= 0) sceAudioOutClose(port);
        }
    }
    kernel_set_ucred_authid(getpid(), own);
    say("done");
    return 0;
}
