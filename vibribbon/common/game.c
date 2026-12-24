/* Boots the recompiled game on the PSXRecomp runtime: the same init order as
 * the desktop frontend (runtime/src/main.cpp), minus its window, netplay and
 * launcher. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <SDL.h>

#include "cpu_state.h"
#include "gpu.h"
#include "sio.h"
#include "psx_bios_backend.h"
#include "psx_scheduler.h"
#include "host.h"

extern uint32_t psx_read_word(uint32_t);
extern void     psx_write_word(uint32_t, uint32_t);
extern uint16_t psx_read_half(uint32_t);
extern void     psx_write_half(uint32_t, uint16_t);
extern uint8_t  psx_read_byte(uint32_t);
extern void     psx_write_byte(uint32_t, uint8_t);

extern void memory_init(const char *bios_path);
extern void memory_set_sr_ptr(uint32_t *sr);
extern void psx_irq_set_cause_ptr(uint32_t *cause);
extern void dma_init(void);
extern void mdec_init(void);
extern void timers_init(void);
extern void interrupts_init(void);
extern void spu_init(void);
extern void spu_render(int16_t *out_stereo, int frames);
extern void gpu_init(void);
extern void cdrom_init(const char *disc_path);
extern void psx_icache_reset(void);
extern void psx_cycles_reset_for_boot(void);
extern void dirty_ram_register_text_image(uint32_t phys, const uint8_t *bytes, uint32_t len);

/* MAIN_G.EXE's code, generated from the disc (scripts/textimage.py). */
extern const uint32_t vib_text_address, vib_text_length;
extern const uint8_t vib_text_image[];

static CPUState s_cpu;
static volatile unsigned s_frames;

/* libfat only commits a file's directory entry on close, so reopen per line:
 * the log then survives a hang or a power cut. */
static void log_line(const char *line)
{
    static int opened;
    char path[256];
    host_console(line);
    snprintf(path, sizeof(path), "%slog.txt", host_app_dir());
    FILE *f = fopen(path, opened ? "a" : "w");
    if (!f) return;
    opened = 1;
    fputs(line, f);
    fclose(f);
}

void vib_log(const char *fmt, ...)
{
    char line[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    log_line(line);
}

void vib_fatal(const char *fmt, ...)
{
    static char msg[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    log_line("FATAL: ");
    log_line(msg);
    log_line("\n");
    host_fatal_screen(msg);
}

/* The runtime's fatal paths end here (patches/psxrecomp-console.patch). */
void psx_console_fatal(const char *msg)
{
    vib_fatal("%s", msg);
}

#ifdef VIB_EXIT_SECONDS
/* Test builds: write the display rectangle of VRAM as a binary PPM. */
static void dump_ppm(const char *name, int x, int y, int w, int h)
{
    const uint16_t *vram = gpu_get_vram();
    char path[256];
    snprintf(path, sizeof(path), "%s%s", host_app_dir(), name);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    if (w <= 0 || w > 1024) w = 1024;
    if (h <= 0 || h > 512) h = 512;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int j = 0; j < h; j++) {
        static uint8_t row[1024 * 3];
        for (int i = 0; i < w; i++) {
            uint16_t p = vram[((y + j) & 511) * 1024 + ((x + i) & 1023)];
            row[i * 3 + 0] = (uint8_t)((p & 31) << 3);
            row[i * 3 + 1] = (uint8_t)(((p >> 5) & 31) << 3);
            row[i * 3 + 2] = (uint8_t)(((p >> 10) & 31) << 3);
        }
        fwrite(row, 3, (size_t)w, f);
    }
    fclose(f);
}

/* Test builds report progress, then exit, so an unattended run ends itself. */
static int watchdog(void *arg)
{
    (void)arg;
    for (int i = 1; i <= VIB_EXIT_SECONDS; i++) {
        SDL_Delay(1000);
        if (i % 5 == 0)
            vib_log("t=%ds frames=%u pc=%08X ra=%08X sp=%08X\n", i, s_frames,
                    (unsigned)s_cpu.pc, (unsigned)s_cpu.gpr[31], (unsigned)s_cpu.gpr[29]);
    }
    GpuDisplayInfo di;
    gpu_get_display_info(&di);
    dump_ppm("final.ppm", (int)di.display_x, (int)di.display_y, (int)di.width, (int)di.height);
    dump_ppm("vram.ppm", 0, 0, 1024, 512);
    vib_log("watchdog: done after %u frames\n", s_frames);
    host_exit();
}
#endif

/* scripts/gen.sh --no-game overrides this. */
__attribute__((weak)) int vib_built_without_game(void) { return 0; }

static void on_vblank(void)
{
    static unsigned rest;
    static int16_t audio[1024 * 2];

    s_frames++;
    if (!host_running()) host_exit();
    sio_set_pad_state_slot(0, host_pad());

    /* PAL: 44100 Hz over 50 vblanks a second */
    rest += 44100;
    int n = (int)(rest / 50);
    rest %= 50;
    spu_render(audio, n);
    host_audio_push(audio, n);

    GpuDisplayInfo di;
    gpu_get_display_info(&di);
    if (s_frames % 300 == 0)
        vib_log("frame %u display %ux%u at (%u,%u) disabled=%d\n", s_frames,
                (unsigned)di.width, (unsigned)di.height, (unsigned)di.display_x,
                (unsigned)di.display_y, (int)di.disabled);
#ifdef VIB_EXIT_SECONDS
    if (s_frames == 300 || s_frames == 900 || s_frames == 1800 || s_frames == 3600) {
        char name[32];
        snprintf(name, sizeof(name), "dump_%05u.ppm", s_frames);
        dump_ppm(name, (int)di.display_x, (int)di.display_y, (int)di.width, (int)di.height);
    }
#endif
    if (!di.disabled)
        host_present(gpu_get_vram(), (int)di.display_x, (int)di.display_y,
                     (int)di.width, (int)di.height);
}

void vib_run_game(void)
{
    static char bios[256], cue[256];
    snprintf(bios, sizeof(bios), "%sopenbios.bin", host_app_dir());
    snprintf(cue, sizeof(cue), "%sdisc/Vib-Ribbon (Europe) (En,Fr,De,Es,It).cue", host_app_dir());

    vib_log("Vib-Ribbon (recompiled) starting\n");
    host_input_init();
    host_audio_init();

    if (vib_built_without_game())
        vib_fatal("This build does not contain the game.\n"
                  "Build it from your own disc: see vibribbon/README.md.");

    /* Say which file is missing rather than failing somewhere inside the game. */
    const char *needed[] = { bios, cue };
    for (int i = 0; i < 2; i++) {
        FILE *f = fopen(needed[i], "rb");
        if (!f) vib_fatal("Missing file:\n%s", needed[i]);
        fclose(f);
    }

    if (!psx_bios_bundled() || !psx_bios_activate(psx_bios_bundled()))
        vib_fatal("no bundled BIOS backend");

    s_cpu.read_word  = psx_read_word;
    s_cpu.write_word = psx_write_word;
    s_cpu.read_half  = psx_read_half;
    s_cpu.write_half = psx_write_half;
    s_cpu.read_byte  = psx_read_byte;
    s_cpu.write_byte = psx_write_byte;

    psx_cycles_reset_for_boot();
    memory_init(bios);
    gpu_init();
    dma_init();
    mdec_init();
    timers_init();
    interrupts_init();
    sio_init();
    spu_init();
    cdrom_init(cue);

    /* Without a reference image the runtime never trusts the recompiled game
     * code and interprets all of it. It takes ownership of the copy. */
    uint8_t *image = malloc(vib_text_length);
    if (!image) vib_fatal("out of memory");
    memcpy(image, vib_text_image, vib_text_length);
    dirty_ram_register_text_image(vib_text_address & 0x1FFFFFFFu, image, vib_text_length);

    sio_set_pad_connected(0, 1);
    gpu_set_vblank_callback(on_vblank);

    /* Guest threads run on the HLE TCB scheduler: the other one needs host
     * fibers, which no console provides. */
    psx_hle_scheduler_set_default(1);

    psx_icache_reset();
    s_cpu.pc = 0xBFC00000u;
    s_cpu.cop0[12] = 0x00400000u;       /* SR: BEV=1 */
    memory_set_sr_ptr(&s_cpu.cop0[12]);
    psx_irq_set_cause_ptr(&s_cpu.cop0[13]);

#ifdef VIB_EXIT_SECONDS
    SDL_CreateThread(watchdog, "watchdog", NULL);
#endif
    vib_log("executing from PC=0x%08X\n", (unsigned)s_cpu.pc);
    psx_scheduler_run(&s_cpu);

    vib_fatal("guest exited");
}
