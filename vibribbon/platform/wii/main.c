/* Wii host: GX video, AI DMA audio, libwiiinput controllers, SD storage. */
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <gccore.h>
#include <fat.h>
#include <wiiuse/wpad.h>
#include <input_wii.h>

#include "audio_ring.h"
#include "host.h"

static GXRModeObj *s_mode;
static void *s_xfb[2], *s_con;
static int s_fb;
static volatile int s_quit;

const char *host_app_dir(void) { return "sd:/apps/vibribbon/"; }

void host_console(const char *line)
{
    fputs(line, stdout);
    /* mirror to a USB Gecko in slot B (also how emulator runs are observed) */
    if (usb_isgeckoalive(1)) usb_sendbuffer_safe(1, line, strlen(line));
}

void host_fatal_screen(const char *msg)
{
    VIDEO_SetNextFramebuffer(s_con);
    VIDEO_Flush();
    printf("\x1b[2J\n\n  %s\n\n  Press HOME, or A on a GameCube pad, to exit.\n", msg);
    PAD_Init();
    for (;;) {
        VIDEO_WaitVSync();
        WPAD_ScanPads();
        PAD_ScanPads();
        if ((WPAD_ButtonsDown(0) & WPAD_BUTTON_HOME) || (PAD_ButtonsDown(0) & PAD_BUTTON_A) || s_quit)
            exit(1);
    }
}

/* ---- input ---------------------------------------------------------------- */
static void power_off(void) { s_quit = 2; }
static void reset_pressed(u32 irq, void *ctx) { (void)irq; (void)ctx; s_quit = 1; }

void host_input_init(void)
{
    INPUT_InitEx(INPUT_INIT_NO_POINTER);
    SYS_SetPowerCallback(power_off);
    SYS_SetResetCallback(reset_pressed);
}

static uint16_t map_classic(u32 b)
{
    uint16_t p = 0;
    if (b & WPAD_CLASSIC_BUTTON_UP)    p |= PAD_UP;
    if (b & WPAD_CLASSIC_BUTTON_DOWN)  p |= PAD_DOWN;
    if (b & WPAD_CLASSIC_BUTTON_LEFT)  p |= PAD_LEFT;
    if (b & WPAD_CLASSIC_BUTTON_RIGHT) p |= PAD_RIGHT;
    if (b & WPAD_CLASSIC_BUTTON_B)     p |= PAD_CROSS;
    if (b & WPAD_CLASSIC_BUTTON_A)     p |= PAD_CIRCLE;
    if (b & WPAD_CLASSIC_BUTTON_Y)     p |= PAD_SQUARE;
    if (b & WPAD_CLASSIC_BUTTON_X)     p |= PAD_TRIANGLE;
    if (b & WPAD_CLASSIC_BUTTON_FULL_L) p |= PAD_L1;
    if (b & WPAD_CLASSIC_BUTTON_FULL_R) p |= PAD_R1;
    if (b & WPAD_CLASSIC_BUTTON_ZL)    p |= PAD_L2;
    if (b & WPAD_CLASSIC_BUTTON_ZR)    p |= PAD_R2;
    if (b & WPAD_CLASSIC_BUTTON_PLUS)  p |= PAD_START;
    if (b & WPAD_CLASSIC_BUTTON_MINUS) p |= PAD_SELECT;
    return p;
}

static uint16_t map_gamecube(u32 b)
{
    uint16_t p = 0;
    if (b & PAD_BUTTON_UP)    p |= PAD_UP;
    if (b & PAD_BUTTON_DOWN)  p |= PAD_DOWN;
    if (b & PAD_BUTTON_LEFT)  p |= PAD_LEFT;
    if (b & PAD_BUTTON_RIGHT) p |= PAD_RIGHT;
    if (b & PAD_BUTTON_A)     p |= PAD_CROSS;
    if (b & PAD_BUTTON_B)     p |= PAD_SQUARE;
    if (b & PAD_BUTTON_X)     p |= PAD_CIRCLE;
    if (b & PAD_BUTTON_Y)     p |= PAD_TRIANGLE;
    if (b & PAD_TRIGGER_L)    p |= PAD_L1;
    if (b & PAD_TRIGGER_R)    p |= PAD_R1;
    if (b & PAD_TRIGGER_Z)    p |= PAD_R2;
    if (b & PAD_BUTTON_START) p |= PAD_START;
    return p;
}

/* Held sideways. The four obstacle buttons sit under two thumbs the way they do
 * on a PlayStation pad: left = L1, down = down, 2 = cross, 1 = R1. */
static uint16_t map_sideways(u32 b)
{
    uint16_t p = 0;
    if (b & WPAD_BUTTON_RIGHT) p |= PAD_UP;
    if (b & WPAD_BUTTON_LEFT)  p |= PAD_DOWN;
    if (b & WPAD_BUTTON_UP)    p |= PAD_LEFT | PAD_L1;
    if (b & WPAD_BUTTON_DOWN)  p |= PAD_RIGHT;
    if (b & WPAD_BUTTON_2)     p |= PAD_CROSS;
    if (b & WPAD_BUTTON_1)     p |= PAD_R1;
    if (b & WPAD_BUTTON_A)     p |= PAD_CIRCLE;
    if (b & WPAD_BUTTON_B)     p |= PAD_TRIANGLE;
    if (b & WPAD_BUTTON_PLUS)  p |= PAD_START;
    if (b & WPAD_BUTTON_MINUS) p |= PAD_SELECT;
    return p;
}

uint16_t host_pad(void)
{
    uint16_t p = 0;
    INPUT_Update();
    for (int i = 0; i < INPUT_DeviceCount(); i++) {
        input_device d;
        if (!INPUT_DeviceGet(i, &d)) continue;
        if (d.held & WPAD_BUTTON_HOME) s_quit = 1;
        switch (d.kind) {
        case INPUT_DEV_GAMECUBE:
        case INPUT_DEV_GCADAPTER:
        case INPUT_DEV_USBPAD:
            p |= map_gamecube(d.raw);
            break;
        case INPUT_DEV_PRO:
            p |= map_classic(d.raw);
            break;
        case INPUT_DEV_WIIMOTE:
            if (strcmp(d.name, "Classic") == 0) p |= map_classic(d.raw_ext);
            else p |= map_sideways(d.raw);
            break;
        default:
            p |= map_sideways(d.held);
            break;
        }
    }
    p |= map_sideways(INPUT_KeyboardPadHeld());
    return (uint16_t)~p;
}

int host_running(void) { return !s_quit; }

void host_exit(void)
{
    AUDIO_StopDMA();
    fatUnmount("sd");
#ifdef VIB_EXIT_SECONDS
    SYS_ResetSystem(SYS_POWEROFF, 0, 0);    /* ends an emulator run */
#endif
    if (s_quit == 2) SYS_ResetSystem(SYS_POWEROFF, 0, 0);
    exit(0);
}

/* ---- video ---------------------------------------------------------------- */
#define TEX_W 1024
#define TEX_H 512
static u16 *s_tex;
static u8 s_fifo[256 * 1024] ATTRIBUTE_ALIGN(32);

static void video_init(void)
{
    VIDEO_Init();
    s_mode = VIDEO_GetPreferredMode(NULL);
    for (int i = 0; i < 2; i++) {
        s_xfb[i] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(s_mode));
        VIDEO_ClearFrameBuffer(s_mode, s_xfb[i], COLOR_BLACK);
    }
    s_con = MEM_K0_TO_K1(SYS_AllocateFramebuffer(s_mode));
    VIDEO_ClearFrameBuffer(s_mode, s_con, COLOR_BLACK);
    VIDEO_Configure(s_mode);
    VIDEO_SetNextFramebuffer(s_con);
    VIDEO_SetBlack(false);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    if (s_mode->viTVMode & VI_NON_INTERLACE) VIDEO_WaitVSync();
    CON_Init(s_con, 20, 20, s_mode->fbWidth, s_mode->xfbHeight, s_mode->fbWidth * VI_DISPLAY_PIX_SZ);

    GX_Init(s_fifo, sizeof(s_fifo));
    GX_SetCopyClear((GXColor){0, 0, 0, 255}, GX_MAX_Z24);
    GX_SetViewport(0, 0, s_mode->fbWidth, s_mode->efbHeight, 0, 1);
    GX_SetScissor(0, 0, s_mode->fbWidth, s_mode->efbHeight);
    GX_SetDispCopySrc(0, 0, s_mode->fbWidth, s_mode->efbHeight);
    GX_SetDispCopyDst(s_mode->fbWidth, s_mode->xfbHeight);
    GX_SetDispCopyYScale((f32)s_mode->xfbHeight / (f32)s_mode->efbHeight);
    GX_SetCopyFilter(s_mode->aa, s_mode->sample_pattern, GX_TRUE, s_mode->vfilter);
    GX_SetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
    GX_SetCullMode(GX_CULL_NONE);
    GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);

    Mtx44 proj;
    Mtx model;
    guOrtho(proj, 0, 1, 0, 1, 0, 1);
    GX_LoadProjectionMtx(proj, GX_ORTHOGRAPHIC);
    guMtxIdentity(model);
    GX_LoadPosMtxImm(model, GX_PNMTX0);
    GX_ClearVtxDesc();
    GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GX_SetNumChans(0);
    GX_SetNumTexGens(1);
    GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GX_SetNumTevStages(1);
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLORNULL);
    GX_SetTevOp(GX_TEVSTAGE0, GX_REPLACE);

    s_tex = memalign(32, TEX_W * TEX_H * 2);
}

void host_present(const uint16_t *vram, int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0 || !s_tex) return;
    if (w > TEX_W) w = TEX_W;
    if (h > TEX_H) h = TEX_H;
    const int tw = (w + 3) & ~3, th = (h + 3) & ~3;

    /* RGB5A3 textures are stored as 4x4 tiles */
    u16 *out = s_tex;
    for (int ty = 0; ty < th; ty += 4)
        for (int tx = 0; tx < tw; tx += 4)
            for (int j = 0; j < 4; j++) {
                const uint16_t *row = vram + (((y + ty + j) & 511) << 10);
                for (int i = 0; i < 4; i++) {
                    u16 p = row[(x + tx + i) & 1023];
                    *out++ = (u16)(0x8000 | ((p & 31) << 10) | (p & 0x3E0) | ((p >> 10) & 31));
                }
            }
    DCFlushRange(s_tex, (u32)tw * th * 2);

    GXTexObj obj;
    GX_InitTexObj(&obj, s_tex, tw, th, GX_TF_RGB5A3, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GX_InvalidateTexAll();
    GX_LoadTexObj(&obj, GX_TEXMAP0);

    const f32 s = (f32)w / tw, t = (f32)h / th;
    GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
    GX_Position2f32(0, 0); GX_TexCoord2f32(0, 0);
    GX_Position2f32(1, 0); GX_TexCoord2f32(s, 0);
    GX_Position2f32(1, 1); GX_TexCoord2f32(s, t);
    GX_Position2f32(0, 1); GX_TexCoord2f32(0, t);
    GX_End();

    /* no vsync wait: the game is paced by the audio queue */
    s_fb ^= 1;
    GX_CopyDisp(s_xfb[s_fb], GX_TRUE);
    GX_DrawDone();
    VIDEO_SetNextFramebuffer(s_xfb[s_fb]);
    VIDEO_Flush();
}

/* ---- audio ---------------------------------------------------------------- */
#define DMA_FRAMES 512
static s16 s_dma[2][DMA_FRAMES * 2] ATTRIBUTE_ALIGN(32);

static void dma_done(void)
{
    static int which;
    which ^= 1;
    s16 *buf = s_dma[which];
    ring_pull(buf, DMA_FRAMES);
    for (int i = 0; i < DMA_FRAMES * 2; i += 2) {   /* the AI wants right, left */
        s16 l = buf[i];
        buf[i] = buf[i + 1];
        buf[i + 1] = l;
    }
    DCFlushRange(buf, sizeof(s_dma[0]));
    AUDIO_InitDMA((u32)buf, sizeof(s_dma[0]));
}

void host_audio_init(void)
{
    AUDIO_Init(NULL);
    AUDIO_SetDSPSampleRate(AI_SAMPLERATE_48KHZ);
    AUDIO_RegisterDMACallback(dma_done);
    DCFlushRange(s_dma, sizeof(s_dma));
    AUDIO_InitDMA((u32)s_dma[0], sizeof(s_dma[0]));
    AUDIO_StartDMA();
}

void host_audio_push(const int16_t *stereo, int frames)
{
    /* wait for room, but never hang the game if the DMA is not running */
    for (int i = 0; ring_fill() > RING_TARGET && i < 100; i++) usleep(1000);
    ring_push_44100(stereo, frames);
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    SYS_STDIO_Report(false);
    video_init();
    if (!fatInitDefault()) host_fatal_screen("SD card not found");
    vib_run_game();
    return 0;
}
