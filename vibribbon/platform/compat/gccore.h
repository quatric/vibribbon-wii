/* The slice of libogc that wii_game.c and wii_audio.c call, implemented on
 * SDL2 in platform/sdl/main.c so those files build unchanged elsewhere. */
#ifndef VIB_COMPAT_GCCORE_H
#define VIB_COMPAT_GCCORE_H
#include <stddef.h>
#include <unistd.h>
#include "gctypes.h"

#define AI_SAMPLERATE_48KHZ 1
#define LWP_PRIO_HIGHEST    127

typedef void *lwp_t;
int LWP_CreateThread(lwp_t *thread, void *(*entry)(void *), void *arg, void *stack, u32 stack_size, u8 prio);

void AUDIO_Init(u32 *stack);
void AUDIO_SetDSPSampleRate(u8 rate);
void AUDIO_RegisterDMACallback(void (*callback)(void));
void AUDIO_InitDMA(u32 start, u32 bytes);
void AUDIO_StartDMA(void);
/* An address does not fit u32 on 64-bit hosts: DCFlushRange, which always
 * precedes AUDIO_InitDMA on the same block, records the pointer. */
#define DCFlushRange vib_dc_flush /* the Wii U SDK has its own */
void DCFlushRange(void *start, u32 bytes);
#endif
