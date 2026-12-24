/* What each console has to provide. Everything else is shared. */
#ifndef VIB_HOST_H
#define VIB_HOST_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* shared (common/game.c) */
void vib_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void vib_fatal(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));
void vib_run_game(void);

/* per platform */
const char *host_app_dir(void);             /* ends in '/' */
void host_console(const char *line);        /* debug output, not the log file */
void host_fatal_screen(const char *msg) __attribute__((noreturn));
void host_input_init(void);
uint16_t host_pad(void);                    /* PS1 pad word, active low */
void host_present(const uint16_t *vram_1024x512, int x, int y, int w, int h);
void host_audio_init(void);                 /* 44100 Hz stereo s16 */
void host_audio_push(const int16_t *stereo, int frames);
int  host_running(void);                    /* 0 once the user asks to quit */
void host_exit(void) __attribute__((noreturn));

#ifdef __cplusplus
}
#endif

/* PS1 pad bits, in the order the SIO word uses them. */
enum {
    PAD_SELECT = 1 << 0, PAD_L3 = 1 << 1, PAD_R3 = 1 << 2, PAD_START = 1 << 3,
    PAD_UP = 1 << 4, PAD_RIGHT = 1 << 5, PAD_DOWN = 1 << 6, PAD_LEFT = 1 << 7,
    PAD_L2 = 1 << 8, PAD_R2 = 1 << 9, PAD_L1 = 1 << 10, PAD_R1 = 1 << 11,
    PAD_TRIANGLE = 1 << 12, PAD_CIRCLE = 1 << 13, PAD_CROSS = 1 << 14, PAD_SQUARE = 1 << 15,
};

#endif
