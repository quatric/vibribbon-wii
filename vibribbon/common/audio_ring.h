/* 44.1 kHz game audio resampled into a 48 kHz ring for the console's DMA.
 * One producer (the game thread), one consumer (the audio callback). */
#ifndef VIB_AUDIO_RING_H
#define VIB_AUDIO_RING_H

#include <stdint.h>

#define RING_FRAMES 8192u               /* power of two */
#define RING_TARGET 3840u               /* 80 ms: the producer waits above this */

void     ring_push_44100(const int16_t *stereo, int frames);
unsigned ring_fill(void);
/* Fills `frames` 48 kHz stereo frames, padding with silence when starved. */
void     ring_pull(int16_t *stereo, unsigned frames);

#endif
