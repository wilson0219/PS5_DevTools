// Can a payload make sound over whatever is running? Opens an audio port of each
// type in turn and plays two quiet beeps on it, timing the writes: a port the
// system mixes in paces them at the sample rate.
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

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

static void beep(int port, double hz, double seconds)
{
    static int16_t buf[256 * 2];
    static double phase;
    int blocks = (int)(seconds * 48000 / 256);
    for (int b = 0; b < blocks; b++) {
        for (int i = 0; i < 256; i++) {
            double env = fmin(1.0, fmin((b * 256 + i) / 480.0, (blocks * 256 - b * 256 - i) / 480.0));
            int16_t s = (int16_t)(2000 * env * sin(phase));
            phase += 2 * M_PI * hz / 48000;
            buf[2 * i] = buf[2 * i + 1] = s;
        }
        sceAudioOutOutput(port, buf);
    }
}

int main(void)
{
    g_log = fopen("/data/devtools-probe.log", "w");
    int user = -1;
    say("UserServiceInitialize %x", sceUserServiceInitialize(NULL));
    say("GetForegroundUser %x user %x", sceUserServiceGetForegroundUser(&user), user);
    say("AudioOutInit %x", sceAudioOutInit());
    static const struct { int type; const char *name; } types[] = {{0, "MAIN"}, {1, "BGM"}, {3, "VOICE"}, {4, "PERSONAL"}};
    for (unsigned t = 0; t < sizeof types / sizeof *types; t++) {
        int port = sceAudioOutOpen(user, types[t].type, 0, 256, 48000, 1 /* S16 stereo */);
        if (port < 0) port = sceAudioOutOpen(0xff /* system */, types[t].type, 0, 256, 48000, 1);
        say("open %s: %x", types[t].name, port);
        if (port < 0) continue;
        double t0 = now();
        beep(port, 660 + 220 * t, 0.35);
        sceAudioOutOutput(port, NULL);   // drain
        double t1 = now();
        say("  0.35 s of audio took %.3f s to write (paced if near 0.35)", t1 - t0);
        usleep(200000);
        beep(port, 660 + 220 * t, 0.35);
        sceAudioOutOutput(port, NULL);
        sceAudioOutClose(port);
        usleep(600000);
    }
    say("done");
    return 0;
}
