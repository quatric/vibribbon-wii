/* Wii U, Switch and desktop host. The game loop, SPU timing, disc reader and
 * speed-ups are the Wii sources (source/); this file is their video, input,
 * audio output, threads and exit, on SDL2 and the quatric input libraries. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <SDL.h>

#include "gccore.h"
#include "wii_host.h"

#if defined(__WIIU__)
#include <coreinit/spinlock.h>
#include <padscore/wpad.h>
#include <vpad/input.h>
#include <input_wiiu.h>
#define APP_DIR "fs:/vol/external01/wiiu/apps/vibribbon/"
#elif defined(__SWITCH__)
#include <switch.h>
#include <input_switch.h>
#define APP_DIR "sdmc:/switch/vibribbon/"
#else
#include <pthread.h>
#define APP_DIR "./"
#endif

/* The Wii bits wii_game.c maps to PlayStation buttons (compat/wiiuse/wpad.h). */
#define VB_TRIANGLE 0x0001 /* "2" */
#define VB_SQUARE   0x0002 /* "1" */
#define VB_CIRCLE   0x0004 /* "B" */
#define VB_CROSS    0x0008 /* "A" */
#define VB_SELECT   0x0010
#define VB_LEFT     0x0100
#define VB_RIGHT    0x0200
#define VB_DOWN     0x0400
#define VB_UP       0x0800
#define VB_START    0x1000

#define VRAM_W 1024
#define VRAM_H 512

static SDL_Window *s_window;
static SDL_Renderer *s_renderer;
static SDL_Texture *s_texture;
static SDL_AudioDeviceID s_audio;
static SDL_threadID s_main_thread;
static SDL_atomic_t s_buttons, s_quit;
static SDL_mutex *s_frame_lock, *s_log_lock;
static uint16_t s_frame[VRAM_W * VRAM_H];
static int s_frame_w, s_frame_h, s_frame_new;

/* ---- log and errors ------------------------------------------------------- */
void wii_log(const char *fmt, ...)
{
    char line[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (s_log_lock) SDL_LockMutex(s_log_lock);
    static int opened;
    FILE *f = fopen(APP_DIR "log.txt", opened ? "a" : "w");
    if (f) {
        opened = 1;
        fputs(line, f);
        fclose(f);
    }
    fputs(line, stdout);
    fflush(stdout);
    if (s_log_lock) SDL_UnlockMutex(s_log_lock);
}

void wii_fatal(const char *fmt, ...)
{
    char msg[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    wii_log("FATAL: %s\n", msg);
    if (SDL_ThreadID() == s_main_thread) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Vib-Ribbon", msg, s_window);
    wii_exit(0);
}

void wii_stage(int n, const char *what) { wii_log("stage %d: %s\n", n, what); }

void wii_dump_ppm(const uint16_t *vram, int x, int y, int w, int h, const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    if (w <= 0 || w > VRAM_W) w = VRAM_W;
    if (h <= 0 || h > VRAM_H) h = VRAM_H;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            uint16_t p = vram[((y + j) & (VRAM_H - 1)) * VRAM_W + ((x + i) & (VRAM_W - 1))];
            uint8_t rgb[3] = {(uint8_t)((p & 31) << 3), (uint8_t)(((p >> 5) & 31) << 3),
                              (uint8_t)(((p >> 10) & 31) << 3)};
            fwrite(rgb, 1, 3, f);
        }
    fclose(f);
}

void wii_dump_xfb(const char *path) { (void)path; }

/* ---- video ---------------------------------------------------------------- */
/* Called on the guest thread: keep a copy for the main thread to draw. */
void wii_present(const uint16_t *vram, int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0) return;
    if (w > VRAM_W) w = VRAM_W;
    if (h > VRAM_H) h = VRAM_H;
    SDL_LockMutex(s_frame_lock);
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            s_frame[j * VRAM_W + i] = vram[((y + j) & (VRAM_H - 1)) * VRAM_W + ((x + i) & (VRAM_W - 1))];
    s_frame_w = w;
    s_frame_h = h;
    s_frame_new = 1;
    SDL_UnlockMutex(s_frame_lock);
}

static void draw(void)
{
    SDL_Rect src = {0, 0, 0, 0};
    SDL_LockMutex(s_frame_lock);
    if (s_frame_new) {
        src.w = s_frame_w;
        src.h = s_frame_h;
        SDL_UpdateTexture(s_texture, &src, s_frame, VRAM_W * 2);
        s_frame_new = 0;
    }
    SDL_UnlockMutex(s_frame_lock);
    if (!src.w) return;

    int w, h;
    SDL_GetRendererOutputSize(s_renderer, &w, &h);
    SDL_Rect dst = {0, 0, w, h}; /* 4:3, centred */
    if (w * 3 > h * 4) {
        dst.w = h * 4 / 3;
        dst.x = (w - dst.w) / 2;
    } else {
        dst.h = w * 3 / 4;
        dst.y = (h - dst.h) / 2;
    }
    SDL_SetRenderDrawColor(s_renderer, 0, 0, 0, 255);
    SDL_RenderClear(s_renderer);
    SDL_RenderCopy(s_renderer, s_texture, &src, &dst);
    SDL_RenderPresent(s_renderer);
}

/* ---- input ---------------------------------------------------------------- */
#define MAP(bits, mask, vb) do { if ((bits) & (mask)) p |= (vb); } while (0)

#if defined(__WIIU__) || defined(__SWITCH__)
/* Sideways controllers (Wii Remote, single Joy-Con). `held` is already rotated
 * into WPAD_BUTTON_* terms by the input library. */
static uint32_t map_sideways(uint32_t b)
{
    uint32_t p = 0;
    MAP(b, WPAD_BUTTON_UP, VB_UP);       MAP(b, WPAD_BUTTON_DOWN, VB_DOWN);
    MAP(b, WPAD_BUTTON_LEFT, VB_LEFT);   MAP(b, WPAD_BUTTON_RIGHT, VB_RIGHT);
    MAP(b, WPAD_BUTTON_2, VB_CROSS);     MAP(b, WPAD_BUTTON_1, VB_CIRCLE);
    MAP(b, WPAD_BUTTON_A, VB_TRIANGLE);  MAP(b, WPAD_BUTTON_B, VB_SQUARE);
    MAP(b, WPAD_BUTTON_PLUS, VB_START);  MAP(b, WPAD_BUTTON_MINUS, VB_SELECT);
    return p;
}
#endif

#if defined(__WIIU__)
static uint32_t map_device(const input_device *d)
{
    uint32_t p = 0;
    const uint32_t b = d->raw;
    switch (d->kind) {
    case INPUT_DEV_GAMEPAD:
        MAP(b, VPAD_BUTTON_UP, VB_UP);       MAP(b, VPAD_BUTTON_DOWN, VB_DOWN);
        MAP(b, VPAD_BUTTON_LEFT, VB_LEFT);   MAP(b, VPAD_BUTTON_RIGHT, VB_RIGHT);
        MAP(b, VPAD_BUTTON_B, VB_CROSS);     MAP(b, VPAD_BUTTON_A, VB_CIRCLE);
        MAP(b, VPAD_BUTTON_Y, VB_SQUARE);    MAP(b, VPAD_BUTTON_X, VB_TRIANGLE);
        MAP(b, VPAD_BUTTON_PLUS, VB_START);  MAP(b, VPAD_BUTTON_MINUS, VB_SELECT);
        break;
    case INPUT_DEV_PRO:
        MAP(b, WPAD_PRO_BUTTON_UP, VB_UP);      MAP(b, WPAD_PRO_BUTTON_DOWN, VB_DOWN);
        MAP(b, WPAD_PRO_BUTTON_LEFT, VB_LEFT);  MAP(b, WPAD_PRO_BUTTON_RIGHT, VB_RIGHT);
        MAP(b, WPAD_PRO_BUTTON_B, VB_CROSS);    MAP(b, WPAD_PRO_BUTTON_A, VB_CIRCLE);
        MAP(b, WPAD_PRO_BUTTON_Y, VB_SQUARE);   MAP(b, WPAD_PRO_BUTTON_X, VB_TRIANGLE);
        MAP(b, WPAD_PRO_BUTTON_PLUS, VB_START); MAP(b, WPAD_PRO_BUTTON_MINUS, VB_SELECT);
        break;
    case INPUT_DEV_WIIMOTE: {
        const uint32_t c = d->raw_ext;
        if (strcmp(d->name, "Classic") != 0) return map_sideways(d->raw);
        MAP(c, WPAD_CLASSIC_BUTTON_UP, VB_UP);      MAP(c, WPAD_CLASSIC_BUTTON_DOWN, VB_DOWN);
        MAP(c, WPAD_CLASSIC_BUTTON_LEFT, VB_LEFT);  MAP(c, WPAD_CLASSIC_BUTTON_RIGHT, VB_RIGHT);
        MAP(c, WPAD_CLASSIC_BUTTON_B, VB_CROSS);    MAP(c, WPAD_CLASSIC_BUTTON_A, VB_CIRCLE);
        MAP(c, WPAD_CLASSIC_BUTTON_Y, VB_SQUARE);   MAP(c, WPAD_CLASSIC_BUTTON_X, VB_TRIANGLE);
        MAP(c, WPAD_CLASSIC_BUTTON_PLUS, VB_START); MAP(c, WPAD_CLASSIC_BUTTON_MINUS, VB_SELECT);
        break;
    }
    default: /* GameCube adapter and USB pads */
        MAP(b, INPUT_GC_UP, VB_UP);       MAP(b, INPUT_GC_DOWN, VB_DOWN);
        MAP(b, INPUT_GC_LEFT, VB_LEFT);   MAP(b, INPUT_GC_RIGHT, VB_RIGHT);
        MAP(b, INPUT_GC_A, VB_CROSS);     MAP(b, INPUT_GC_X, VB_CIRCLE);
        MAP(b, INPUT_GC_B, VB_SQUARE);    MAP(b, INPUT_GC_Y, VB_TRIANGLE);
        MAP(b, INPUT_GC_START, VB_START); MAP(b, INPUT_GC_Z, VB_START);
        MAP(b, INPUT_GC_L, VB_SELECT);
        break;
    }
    return p;
}
#elif defined(__SWITCH__)
static uint32_t map_device(const input_device *d)
{
    uint32_t p = 0;
    const uint64_t b = d->raw;
    if (d->kind == INPUT_DEV_JOYCON_LEFT || d->kind == INPUT_DEV_JOYCON_RIGHT) return map_sideways(d->held);
    MAP(b, HidNpadButton_Up, VB_UP);       MAP(b, HidNpadButton_Down, VB_DOWN);
    MAP(b, HidNpadButton_Left, VB_LEFT);   MAP(b, HidNpadButton_Right, VB_RIGHT);
    MAP(b, HidNpadButton_B, VB_CROSS);     MAP(b, HidNpadButton_A, VB_CIRCLE);
    MAP(b, HidNpadButton_Y, VB_SQUARE);    MAP(b, HidNpadButton_X, VB_TRIANGLE);
    MAP(b, HidNpadButton_Plus, VB_START);  MAP(b, HidNpadButton_Minus, VB_SELECT);
    return p;
}
#endif

/* The libraries are driven from the main thread; the guest thread reads the
 * last state through INPUT_PadsHeld. */
static void input_poll(void)
{
    uint32_t p = 0;
#if defined(__WIIU__) || defined(__SWITCH__)
    INPUT_Update();
    for (int i = 0; i < INPUT_DeviceCount(); i++) {
        input_device d;
        if (INPUT_DeviceGet(i, &d)) p |= map_device(&d);
    }
#else
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    MAP(k[SDL_SCANCODE_UP], 1, VB_UP);       MAP(k[SDL_SCANCODE_DOWN], 1, VB_DOWN);
    MAP(k[SDL_SCANCODE_LEFT], 1, VB_LEFT);   MAP(k[SDL_SCANCODE_RIGHT], 1, VB_RIGHT);
    MAP(k[SDL_SCANCODE_X], 1, VB_CROSS);     MAP(k[SDL_SCANCODE_C], 1, VB_CIRCLE);
    MAP(k[SDL_SCANCODE_RETURN], 1, VB_START);
#endif
    SDL_AtomicSet(&s_buttons, (int)p);
}

void vib_input_init(void) {}
void vib_input_update(void) {}
uint32_t vib_input_held(void) { return (uint32_t)SDL_AtomicGet(&s_buttons); }
void wii_set_wpad_power_callback(void) {}

/* A USB music CD needs a driver the other consoles do not have here. */
void wii_usbcd_init(void) {}
void wii_usbcd_shutdown(void) {}
int wii_usbcd_take_event(void) { return 0; }
int wii_usbcd_toc(void *toc) { (void)toc; return 0; }
int wii_usbcd_read(uint32_t lba, uint8_t *out) { (void)lba; (void)out; return 0; }

/* ---- audio ---------------------------------------------------------------- */
/* wii_audio.c drives the Wii's audio DMA: each block that starts playing calls
 * back to queue the next one. SDL's callback plays the part of the hardware. */
static void (*s_dma_callback)(void);
static const int16_t *s_flushed, *s_next, *s_playing;
static u32 s_next_frames, s_playing_frames, s_pos;

void DCFlushRange(void *start, u32 bytes) { (void)bytes; s_flushed = (const int16_t *)start; }
void AUDIO_Init(u32 *stack) { (void)stack; }
void AUDIO_SetDSPSampleRate(u8 rate) { (void)rate; }
void AUDIO_RegisterDMACallback(void (*callback)(void)) { s_dma_callback = callback; }
void AUDIO_InitDMA(u32 start, u32 bytes)
{
    (void)start;
    s_next = s_flushed;
    s_next_frames = bytes / 4u;
}

static void audio_callback(void *user, Uint8 *stream, int len)
{
    (void)user;
    int16_t *out = (int16_t *)stream;
    for (int n = len / 4; n > 0; n--, out += 2) {
        if (s_pos >= s_playing_frames) {
            s_playing = s_next;
            s_playing_frames = s_next_frames;
            s_pos = 0;
            if (s_dma_callback) s_dma_callback();
        }
        if (!s_playing) {
            out[0] = out[1] = 0;
            continue;
        }
        /* wii_audio.c packs right<<16 | left: in memory that is left, right on
         * little-endian hosts and right, left (as the Wii wants) on big. */
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
        out[0] = s_playing[s_pos * 2 + 1];
        out[1] = s_playing[s_pos * 2];
#else
        out[0] = s_playing[s_pos * 2];
        out[1] = s_playing[s_pos * 2 + 1];
#endif
        s_pos++;
    }
}

void AUDIO_StartDMA(void)
{
    SDL_AudioSpec want;
    memset(&want, 0, sizeof(want));
    want.freq = 48000;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 512;
    want.callback = audio_callback;
    s_audio = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
    if (!s_audio) wii_fatal("no audio: %s", SDL_GetError());
    SDL_PauseAudioDevice(s_audio, 0);
}

/* ---- threads, time, locks ------------------------------------------------- */
struct thread_args {
    void *(*entry)(void *);
    void *arg;
};

static int thread_tramp(void *p)
{
    struct thread_args a = *(struct thread_args *)p;
    free(p);
    a.entry(a.arg);
    return 0;
}

int LWP_CreateThread(lwp_t *thread, void *(*entry)(void *), void *arg, void *stack, u32 stack_size, u8 prio)
{
    (void)stack; (void)prio; /* SDL allocates the stack itself */
    struct thread_args *a = (struct thread_args *)malloc(sizeof(*a));
    if (!a) return -1;
    a->entry = entry;
    a->arg = arg;
    if (stack_size < 64 * 1024) stack_size = 64 * 1024;
    SDL_Thread *t = SDL_CreateThreadWithStackSize(thread_tramp, "vib", stack_size, a);
    if (!t) {
        free(a);
        return -1;
    }
    SDL_DetachThread(t);
    if (thread) *thread = t;
    return 0;
}

uint64_t gettime(void)
{
    return (uint64_t)((double)SDL_GetPerformanceCounter() * 1e6 / (double)SDL_GetPerformanceFrequency());
}

#if defined(__WIIU__)
static OSSpinLock s_atomic_lock;
void vib_atomic_lock(void) { OSUninterruptibleSpinLock_Acquire(&s_atomic_lock); }
void vib_atomic_unlock(void) { OSUninterruptibleSpinLock_Release(&s_atomic_lock); }
#else
static SDL_SpinLock s_atomic_lock;
void vib_atomic_lock(void) { SDL_AtomicLock(&s_atomic_lock); }
void vib_atomic_unlock(void) { SDL_AtomicUnlock(&s_atomic_lock); }
#endif

/* ---- exit ----------------------------------------------------------------- */
void wii_exit(int power_off)
{
    (void)power_off;
    if (SDL_ThreadID() != s_main_thread) { /* the main thread does it */
        SDL_AtomicSet(&s_quit, 1);
        for (;;) SDL_Delay(1000);
    }
    if (s_audio) SDL_CloseAudioDevice(s_audio);
#if defined(__WIIU__) || defined(__SWITCH__)
    INPUT_Shutdown();
#endif
    SDL_Quit();
    _exit(0); /* the guest thread is still running */
}

/* Called by the guest each frame, and by the main thread's wait loop, which
 * is where events, input, drawing and exiting happen. */
void wii_exit_poll(uint32_t held)
{
    (void)held;
    if (SDL_ThreadID() != s_main_thread) {
        if (SDL_AtomicGet(&s_quit))
            for (;;) SDL_Delay(1000);
        return;
    }
    SDL_Event e;
    while (SDL_PollEvent(&e))
        if (e.type == SDL_QUIT) SDL_AtomicSet(&s_quit, 1);
#ifdef __SWITCH__
    if (!appletMainLoop()) SDL_AtomicSet(&s_quit, 1);
#endif
    input_poll();
    draw();
#ifdef VIB_EXIT_SECONDS
    if (SDL_GetTicks() >= VIB_EXIT_SECONDS * 1000u) {
        wii_log("watchdog: done\n");
        SDL_AtomicSet(&s_quit, 1);
    }
#endif
    if (SDL_AtomicGet(&s_quit)) wii_exit(0);
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        printf("SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    s_main_thread = SDL_ThreadID();
    s_frame_lock = SDL_CreateMutex();
    s_log_lock = SDL_CreateMutex();
    s_window = SDL_CreateWindow("Vib-Ribbon", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720, 0);
    s_renderer = SDL_CreateRenderer(s_window, -1, 0);
    /* PlayStation pixels are BGR555. */
    s_texture = SDL_CreateTexture(s_renderer, SDL_PIXELFORMAT_BGR555, SDL_TEXTUREACCESS_STREAMING, VRAM_W, VRAM_H);
    if (!s_window || !s_renderer || !s_texture) wii_fatal("video: %s", SDL_GetError());
#if defined(__WIIU__) || defined(__SWITCH__)
    INPUT_InitEx(INPUT_INIT_NO_POINTER);
#endif
    wii_run_game(); /* never returns: its wait loop calls wii_exit_poll */
    return 0;
}
