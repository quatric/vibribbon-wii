/* Headless desktop host used to test the shared core. Runs as fast as it can.
 *   vibribbon-host <data dir with openbios.bin and disc/> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <execinfo.h>
#include <signal.h>
#include <unistd.h>
#include "host.h"

static void crashed(int sig)
{
    void *bt[48];
    int n = backtrace(bt, 48);
    fprintf(stderr, "host: signal %d\n", sig);
    backtrace_symbols_fd(bt, n, 2);
    _exit(128 + sig);
}

static char s_dir[512] = "./";
static uint64_t s_audio_frames, s_audio_loud;

const char *host_app_dir(void) { return s_dir; }
void host_console(const char *line) { fputs(line, stdout); fflush(stdout); }
void host_fatal_screen(const char *msg) { (void)msg; exit(1); }
void host_input_init(void) {}

/* VIB_PRESS="frame:padbits,..." holds a button for 10 frames from each frame. */
uint16_t host_pad(void)
{
    static unsigned frame;
    frame++;
    for (const char *p = getenv("VIB_PRESS"); p && *p;) {
        unsigned at = 0, bits = 0;
        if (sscanf(p, "%u:%x", &at, &bits) == 2 && frame >= at && frame < at + 10)
            return (uint16_t)~bits;
        p = strchr(p, ',');
        if (p) p++;
    }
    return 0xFFFF;
}

void host_present(const uint16_t *v, int x, int y, int w, int h)
{ (void)v; (void)x; (void)y; (void)w; (void)h; }
void host_audio_init(void) {}
void host_audio_push(const int16_t *s, int frames)
{
    for (int i = 0; i < frames * 2; i++)
        if (s[i] > 256 || s[i] < -256) s_audio_loud++;
    s_audio_frames += (uint64_t)frames;
}
int host_running(void) { return 1; }
void host_exit(void)
{
    printf("audio frames=%llu loud samples=%llu\n",
           (unsigned long long)s_audio_frames, (unsigned long long)s_audio_loud);
    exit(0);
}

int main(int argc, char **argv)
{
    if (argc > 1) snprintf(s_dir, sizeof(s_dir), "%s/", argv[1]);
    signal(SIGABRT, crashed);
    signal(SIGSEGV, crashed);
    signal(SIGBUS, crashed);
    vib_run_game();
    return 0;
}
