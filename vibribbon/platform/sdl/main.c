/* Wii U and Switch host: SDL2 for video and audio, libwiiuinput or
 * libswitchinput for the controllers. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>

#include "host.h"

#ifdef __WIIU__
#include <coreinit/spinlock.h>
#include <vpad/input.h>
#include <padscore/wpad.h>
#include <whb/log.h>
#include <whb/log_cafe.h>
#include <whb/log_udp.h>
#include <input_wiiu.h>
#define APP_DIR "fs:/vol/external01/wiiu/apps/vibribbon/"
#else
#include <switch.h>
#include <input_switch.h>
#define APP_DIR "sdmc:/switch/vibribbon/"
#endif

static SDL_Window *s_window;
static SDL_Renderer *s_renderer;
static SDL_Texture *s_texture;
static SDL_AudioDeviceID s_audio;
static int s_quit;

const char *host_app_dir(void) { return APP_DIR; }

void host_console(const char *line)
{
#ifdef __WIIU__
    WHBLogWrite(line);
#else
    fputs(line, stdout);
#endif
}

void host_fatal_screen(const char *msg)
{
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Vib-Ribbon", msg, s_window);
    /* Ports without message boxes: hold the log on the card and wait for HOME. */
    while (host_running()) {
        SDL_Delay(50);
    }
    host_exit();
}

/* ---- input ---------------------------------------------------------------- */
void host_input_init(void)
{
    INPUT_InitEx(INPUT_INIT_NO_POINTER);
}

/* Sideways controllers (Wii Remote, single Joy-Con): the four obstacle buttons
 * under two thumbs. `held` is already rotated into WPAD_BUTTON_* terms. */
static uint16_t map_sideways(uint32_t b)
{
    uint16_t p = 0;
    if (b & WPAD_BUTTON_UP)    p |= PAD_UP;
    if (b & WPAD_BUTTON_DOWN)  p |= PAD_DOWN;
    if (b & WPAD_BUTTON_LEFT)  p |= PAD_LEFT | PAD_L1;
    if (b & WPAD_BUTTON_RIGHT) p |= PAD_RIGHT;
    if (b & WPAD_BUTTON_2)     p |= PAD_CROSS;
    if (b & WPAD_BUTTON_1)     p |= PAD_R1;
    if (b & WPAD_BUTTON_A)     p |= PAD_CIRCLE;
    if (b & WPAD_BUTTON_B)     p |= PAD_TRIANGLE;
    if (b & WPAD_BUTTON_PLUS)  p |= PAD_START;
    if (b & WPAD_BUTTON_MINUS) p |= PAD_SELECT;
    return p;
}

#define MAP(bits, mask, pad) do { if ((bits) & (mask)) p |= (pad); } while (0)

#ifdef __WIIU__
static uint16_t map_device(const input_device *d)
{
    uint16_t p = 0;
    const uint32_t b = d->raw;
    switch (d->kind) {
    case INPUT_DEV_GAMEPAD:
        MAP(b, VPAD_BUTTON_UP, PAD_UP);       MAP(b, VPAD_BUTTON_DOWN, PAD_DOWN);
        MAP(b, VPAD_BUTTON_LEFT, PAD_LEFT);   MAP(b, VPAD_BUTTON_RIGHT, PAD_RIGHT);
        MAP(b, VPAD_BUTTON_B, PAD_CROSS);     MAP(b, VPAD_BUTTON_A, PAD_CIRCLE);
        MAP(b, VPAD_BUTTON_Y, PAD_SQUARE);    MAP(b, VPAD_BUTTON_X, PAD_TRIANGLE);
        MAP(b, VPAD_BUTTON_L, PAD_L1);        MAP(b, VPAD_BUTTON_R, PAD_R1);
        MAP(b, VPAD_BUTTON_ZL, PAD_L2);       MAP(b, VPAD_BUTTON_ZR, PAD_R2);
        MAP(b, VPAD_BUTTON_PLUS, PAD_START);  MAP(b, VPAD_BUTTON_MINUS, PAD_SELECT);
        break;
    case INPUT_DEV_PRO:
        MAP(b, WPAD_PRO_BUTTON_UP, PAD_UP);      MAP(b, WPAD_PRO_BUTTON_DOWN, PAD_DOWN);
        MAP(b, WPAD_PRO_BUTTON_LEFT, PAD_LEFT);  MAP(b, WPAD_PRO_BUTTON_RIGHT, PAD_RIGHT);
        MAP(b, WPAD_PRO_BUTTON_B, PAD_CROSS);    MAP(b, WPAD_PRO_BUTTON_A, PAD_CIRCLE);
        MAP(b, WPAD_PRO_BUTTON_Y, PAD_SQUARE);   MAP(b, WPAD_PRO_BUTTON_X, PAD_TRIANGLE);
        MAP(b, WPAD_PRO_TRIGGER_L, PAD_L1);      MAP(b, WPAD_PRO_TRIGGER_R, PAD_R1);
        MAP(b, WPAD_PRO_TRIGGER_ZL, PAD_L2);     MAP(b, WPAD_PRO_TRIGGER_ZR, PAD_R2);
        MAP(b, WPAD_PRO_BUTTON_PLUS, PAD_START); MAP(b, WPAD_PRO_BUTTON_MINUS, PAD_SELECT);
        break;
    case INPUT_DEV_WIIMOTE: {
        const uint32_t c = d->raw_ext;
        if (strcmp(d->name, "Classic") != 0) return map_sideways(d->raw);
        MAP(c, WPAD_CLASSIC_BUTTON_UP, PAD_UP);      MAP(c, WPAD_CLASSIC_BUTTON_DOWN, PAD_DOWN);
        MAP(c, WPAD_CLASSIC_BUTTON_LEFT, PAD_LEFT);  MAP(c, WPAD_CLASSIC_BUTTON_RIGHT, PAD_RIGHT);
        MAP(c, WPAD_CLASSIC_BUTTON_B, PAD_CROSS);    MAP(c, WPAD_CLASSIC_BUTTON_A, PAD_CIRCLE);
        MAP(c, WPAD_CLASSIC_BUTTON_Y, PAD_SQUARE);   MAP(c, WPAD_CLASSIC_BUTTON_X, PAD_TRIANGLE);
        MAP(c, WPAD_CLASSIC_BUTTON_L, PAD_L1);       MAP(c, WPAD_CLASSIC_BUTTON_R, PAD_R1);
        MAP(c, WPAD_CLASSIC_BUTTON_ZL, PAD_L2);      MAP(c, WPAD_CLASSIC_BUTTON_ZR, PAD_R2);
        MAP(c, WPAD_CLASSIC_BUTTON_PLUS, PAD_START); MAP(c, WPAD_CLASSIC_BUTTON_MINUS, PAD_SELECT);
        break;
    }
    default: /* GameCube adapter and USB pads */
        MAP(b, INPUT_GC_UP, PAD_UP);       MAP(b, INPUT_GC_DOWN, PAD_DOWN);
        MAP(b, INPUT_GC_LEFT, PAD_LEFT);   MAP(b, INPUT_GC_RIGHT, PAD_RIGHT);
        MAP(b, INPUT_GC_A, PAD_CROSS);     MAP(b, INPUT_GC_X, PAD_CIRCLE);
        MAP(b, INPUT_GC_B, PAD_SQUARE);    MAP(b, INPUT_GC_Y, PAD_TRIANGLE);
        MAP(b, INPUT_GC_L, PAD_L1);        MAP(b, INPUT_GC_R, PAD_R1);
        MAP(b, INPUT_GC_Z, PAD_R2);        MAP(b, INPUT_GC_START, PAD_START);
        break;
    }
    return p;
}
#else
static uint16_t map_device(const input_device *d)
{
    uint16_t p = 0;
    const uint64_t b = d->raw;
    if (d->kind == INPUT_DEV_JOYCON_LEFT || d->kind == INPUT_DEV_JOYCON_RIGHT) {
        p = map_sideways(d->held);
        MAP(b, HidNpadButton_AnySL, PAD_L1);
        MAP(b, HidNpadButton_AnySR, PAD_R1);
        return p;
    }
    MAP(b, HidNpadButton_Up, PAD_UP);       MAP(b, HidNpadButton_Down, PAD_DOWN);
    MAP(b, HidNpadButton_Left, PAD_LEFT);   MAP(b, HidNpadButton_Right, PAD_RIGHT);
    MAP(b, HidNpadButton_B, PAD_CROSS);     MAP(b, HidNpadButton_A, PAD_CIRCLE);
    MAP(b, HidNpadButton_Y, PAD_SQUARE);    MAP(b, HidNpadButton_X, PAD_TRIANGLE);
    MAP(b, HidNpadButton_L, PAD_L1);        MAP(b, HidNpadButton_R, PAD_R1);
    MAP(b, HidNpadButton_ZL, PAD_L2);       MAP(b, HidNpadButton_ZR, PAD_R2);
    MAP(b, HidNpadButton_Plus, PAD_START);  MAP(b, HidNpadButton_Minus, PAD_SELECT);
    return p;
}
#endif

uint16_t host_pad(void)
{
    uint16_t p = 0;
    INPUT_Update();
    for (int i = 0; i < INPUT_DeviceCount(); i++) {
        input_device d;
        if (INPUT_DeviceGet(i, &d)) p |= map_device(&d);
    }
    return (uint16_t)~p;
}

/* HOME is handled by the system; SDL reports it as a quit request. */
int host_running(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e))
        if (e.type == SDL_QUIT) s_quit = 1;
    return !s_quit;
}

void host_exit(void)
{
    INPUT_Shutdown();
    if (s_audio) SDL_CloseAudioDevice(s_audio);
    SDL_Quit();
#ifdef __SWITCH__
    socketExit();
#endif
    exit(0);
}

/* ---- video ---------------------------------------------------------------- */
#define TEX_W 1024
#define TEX_H 512

static void video_init(void)
{
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);
    s_window = SDL_CreateWindow("Vib-Ribbon", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                                1280, 720, SDL_WINDOW_FULLSCREEN);
    s_renderer = SDL_CreateRenderer(s_window, -1, SDL_RENDERER_ACCELERATED);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    s_texture = SDL_CreateTexture(s_renderer, SDL_PIXELFORMAT_ARGB8888,
                                  SDL_TEXTUREACCESS_STREAMING, TEX_W, TEX_H);
}

void host_present(const uint16_t *vram, int x, int y, int w, int h)
{
    void *pixels;
    int pitch;
    if (w <= 0 || h <= 0 || !s_texture) return;
    if (w > TEX_W) w = TEX_W;
    if (h > TEX_H) h = TEX_H;
    const SDL_Rect src = { 0, 0, w, h };
    const SDL_Rect dst = { 160, 0, 960, 720 };      /* 4:3 in 720p */

    if (SDL_LockTexture(s_texture, &src, &pixels, &pitch) != 0) return;
    for (int j = 0; j < h; j++) {
        uint32_t *out = (uint32_t *)((uint8_t *)pixels + (size_t)j * pitch);
        const uint16_t *row = vram + (((y + j) & 511) << 10);
        for (int i = 0; i < w; i++) {
            uint16_t p = row[(x + i) & 1023];
            out[i] = 0xFF000000u | ((uint32_t)(p & 31) << 19) | ((uint32_t)(p & 0x3E0) << 6) |
                     ((uint32_t)((p >> 10) & 31) << 3);
        }
    }
    SDL_UnlockTexture(s_texture);
    SDL_SetRenderDrawColor(s_renderer, 0, 0, 0, 255);
    SDL_RenderClear(s_renderer);
    SDL_RenderCopy(s_renderer, s_texture, &src, &dst);
    SDL_RenderPresent(s_renderer);
}

/* ---- audio ---------------------------------------------------------------- */
#define QUEUE_TARGET (44100 * 4 * 80 / 1000)        /* 80 ms in bytes */

void host_audio_init(void)
{
    SDL_AudioSpec want;
    SDL_zero(want);
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    s_audio = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
    if (s_audio) SDL_PauseAudioDevice(s_audio, 0);
    else vib_log("audio: %s\n", SDL_GetError());
}

/* The queue paces the game. Never hang it if audio is not being drained. */
void host_audio_push(const int16_t *stereo, int frames)
{
    if (!s_audio) { SDL_Delay(20); return; }
    for (int i = 0; SDL_GetQueuedAudioSize(s_audio) > QUEUE_TARGET && i < 100; i++)
        SDL_Delay(1);
    SDL_QueueAudio(s_audio, stereo, (uint32_t)frames * 4);
}

#ifdef __WIIU__
/* 32-bit PPC has no 8-byte atomics. */
static OSSpinLock s_lock;
uint64_t __atomic_load_8(const volatile void *p, int mo)
{ (void)mo; OSUninterruptibleSpinLock_Acquire(&s_lock); uint64_t v = *(const volatile uint64_t *)p; OSUninterruptibleSpinLock_Release(&s_lock); return v; }
void __atomic_store_8(volatile void *p, uint64_t v, int mo)
{ (void)mo; OSUninterruptibleSpinLock_Acquire(&s_lock); *(volatile uint64_t *)p = v; OSUninterruptibleSpinLock_Release(&s_lock); }
uint64_t __atomic_fetch_add_8(volatile void *p, uint64_t v, int mo)
{ (void)mo; OSUninterruptibleSpinLock_Acquire(&s_lock); uint64_t o = *(volatile uint64_t *)p; *(volatile uint64_t *)p = o + v; OSUninterruptibleSpinLock_Release(&s_lock); return o; }
#endif

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
#ifdef __WIIU__
    WHBLogCafeInit();
    WHBLogUdpInit();
    OSInitSpinLock(&s_lock);
#else
    socketInitializeDefault();
    nxlinkStdio();
#endif
    video_init();
    vib_run_game();
    return 0;
}
