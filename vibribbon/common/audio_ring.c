#include "audio_ring.h"

static int16_t s_ring[RING_FRAMES * 2];
static unsigned s_head, s_tail;         /* frames, free running */

unsigned ring_fill(void)
{
    return __atomic_load_n(&s_head, __ATOMIC_ACQUIRE) - __atomic_load_n(&s_tail, __ATOMIC_ACQUIRE);
}

void ring_push_44100(const int16_t *in, int frames)
{
    /* linear resampling, position in 1/160 input frames (48000:44100 = 160:147) */
    static int16_t prev[2];
    static unsigned pos;
    unsigned head = s_head;
    for (int i = 0; i < frames; i++, in += 2) {
        for (; pos < 160; pos += 147) {
            if (head - __atomic_load_n(&s_tail, __ATOMIC_ACQUIRE) >= RING_FRAMES) break;
            int16_t *out = &s_ring[(head++ % RING_FRAMES) * 2];
            out[0] = (int16_t)(prev[0] + (in[0] - prev[0]) * (int)pos / 160);
            out[1] = (int16_t)(prev[1] + (in[1] - prev[1]) * (int)pos / 160);
        }
        pos = pos >= 160 ? pos - 160 : 0;
        prev[0] = in[0];
        prev[1] = in[1];
    }
    __atomic_store_n(&s_head, head, __ATOMIC_RELEASE);
}

void ring_pull(int16_t *out, unsigned frames)
{
    unsigned tail = s_tail;
    unsigned head = __atomic_load_n(&s_head, __ATOMIC_ACQUIRE);
    for (unsigned i = 0; i < frames; i++, out += 2) {
        if (tail != head) {
            const int16_t *in = &s_ring[(tail++ % RING_FRAMES) * 2];
            out[0] = in[0];
            out[1] = in[1];
        } else {
            out[0] = out[1] = 0;
        }
    }
    __atomic_store_n(&s_tail, tail, __ATOMIC_RELEASE);
}
