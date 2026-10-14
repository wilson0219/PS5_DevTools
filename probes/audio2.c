// Second audio test, louder, with the port's state and the system's audio focus.
//   1 beep : MAIN port, as the first test
//   2 beeps: MAIN port attached to the foreground title's process
//   3 beeps: BGM port
//   4 beeps: MAIN port attached to the process holding audio focus
#include "common.h"
#include <math.h>
#include <time.h>
#include <unistd.h>

int sceUserServiceInitialize(void *);
int sceUserServiceGetForegroundUser(int *);
int sceAudioOutInit(void);
int sceAudioOutOpen(int user, int type, int index, unsigned len, unsigned freq, unsigned param);
int sceAudioOutOutput(int handle, const void *buf);
int sceAudioOutClose(int handle);
int sceAudioOutSetVolume(int handle, int flag, int *vol);
int sceAudioOutGetFocusEnablePid(int *pid);
int sceAudioOutAttachToApplicationByPid(int handle, int pid);
typedef struct { uint16_t output; uint8_t channel; uint8_t reserved; int16_t volume; uint16_t reroute; uint64_t flag; uint64_t reserved2[2]; } port_state_t;
int sceAudioOutGetPortState(int handle, port_state_t *state);

static void tone(int port, double seconds)
{
    static int16_t buf[512];
    static double phase;
    int blocks = (int)(seconds * 48000 / 256);
    for (int b = 0; b < blocks; b++) {
        for (int i = 0; i < 256; i++) {
            int n = b * 256 + i;
            double env = fmin(1.0, fmin(n / 480.0, (blocks * 256 - n) / 480.0));
            buf[2 * i] = buf[2 * i + 1] = (int16_t)(12000 * env * sin(phase));
            phase += 2 * M_PI * 880 / 48000;
        }
        sceAudioOutOutput(port, buf);
    }
}

static void silence(int port, double seconds)
{
    static int16_t zero[512];
    for (int b = 0; b < (int)(seconds * 48000 / 256); b++) sceAudioOutOutput(port, zero);
}

static pid_t title_pid(void)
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
            if (!strcmp(ki->ki_comm, "eboot.bin")) found = ki->ki_pid;
        }
    free(buf);
    return found;
}

static void run(int user, int type, int beeps, pid_t attach_to)
{
    int port = sceAudioOutOpen(user, type, 0, 256, 48000, 1);
    say("%d beep(s): open type %d as user %x -> %x", beeps, type, user, port);
    if (port < 0) {
        port = sceAudioOutOpen(0xff, type, 0, 256, 48000, 1);
        say("  as the system user ff -> %x", port);
    }
    if (port < 0) return;
    int vol[8] = {32768, 32768, 32768, 32768, 32768, 32768, 32768, 32768};
    say("  SetVolume 0dB: %x", sceAudioOutSetVolume(port, 0xff, vol));
    if (attach_to > 0) say("  AttachToApplicationByPid(%d): %x", attach_to, sceAudioOutAttachToApplicationByPid(port, attach_to));
    port_state_t st;
    memset(&st, 0, sizeof st);
    int r = sceAudioOutGetPortState(port, &st);
    say("  PortState %x: output %u channel %u volume %d reroute %u flag %lx", r, st.output, st.channel, st.volume, st.reroute, st.flag);
    for (int i = 0; i < beeps; i++) { tone(port, 0.4); silence(port, 0.25); }
    sceAudioOutOutput(port, NULL);
    sceAudioOutClose(port);
    usleep(2500000);
}

int main(void)
{
    g_log = fopen("/data/devtools-probe.log", "w");
    int user = -1, focus = -1;
    sceUserServiceInitialize(NULL);
    sceUserServiceGetForegroundUser(&user);
    sceAudioOutInit();
    pid_t game = title_pid();
    int r = sceAudioOutGetFocusEnablePid(&focus);
    say("user %x, title pid %d, own pid %d, FocusEnablePid -> %x (pid %d)", user, game, getpid(), r, focus);
    sleep(12);                      // time to read the message and listen
    run(user, 0, 1, 0);
    run(user, 0, 2, game);
    run(user, 1, 3, 0);
    run(user, 0, 4, focus);
    say("done");
    return 0;
}
