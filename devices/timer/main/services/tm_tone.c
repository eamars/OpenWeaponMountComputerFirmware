/*
 * The tone finder's sums (tm_tone.h).
 */
#include "tm_tone.h"

#include <math.h>

#define MUFF_DB_OCTAVE  5.0f
#define HEARD_DB        (-45.0f)        /* the loudest of the sweep at the microphone, to be judged at all */
#define POINTS_MIN      20
#define EVEN_OUT        2               /* points each side: a single tone's peak or dip is the room's */

float tm_tone_at_ear(tm_sweep_point_t p) {
    return p.db - MUFF_DB_OCTAVE * log2f((float)p.hz / 1000.0f);
}

uint32_t tm_tone_pick(const tm_sweep_point_t *p, int n) {
    if (n < POINTS_MIN) {
        return 0;
    }
    float best = -1000.0f, loudest = -1000.0f;
    uint32_t hz = 0;
    for (int i = EVEN_OUT; i < n - EVEN_OUT; i++) {
        float sum = 0;
        for (int k = -EVEN_OUT; k <= EVEN_OUT; k++) {
            sum += tm_tone_at_ear(p[i + k]);
        }
        loudest = p[i].db > loudest ? p[i].db : loudest;
        if (sum > best) {
            best = sum;
            hz = p[i].hz;
        }
    }
    return loudest < HEARD_DB ? 0 : (hz + 50) / 100 * 100;
}
