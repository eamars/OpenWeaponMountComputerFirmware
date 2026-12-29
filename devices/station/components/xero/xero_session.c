#include "xero_session.h"

#include <math.h>
#include <string.h>

#include "xero_bytes.h"

#define FIT_EPOCH 631065600                     /* its times count from 1989-12-31 UTC */
#define SHOT 388                                /* chrono_shot_data: */
#define SHOT_WHEN 253
#define SHOT_SPEED 0                            /* in thousandths of a m/s */
#define ACCURACY 0.001                          /* the Xero's own, with rifles (its manual) */

/* A message's shape, as the file gives it before the first of them */
typedef struct {
    const uint8_t *field;                       /* three bytes each: number, size, type */
    uint32_t size;                              /* of the whole message; 0: not given yet */
    uint16_t message;
    uint8_t fields;
    bool big;                                   /* its numbers begin with their high byte */
} shape_t;

static uint32_t number(const uint8_t *at, int size, bool big) {
    uint32_t v = 0;
    for (int i = 0; i < size; i++) {
        v |= (uint32_t)at[i] << (8 * (big ? size - 1 - i : i));
    }
    return v;
}

/* A field of four bytes; false when the message has none, or it says it is not known */
static bool field32(const shape_t *s, const uint8_t *message, uint8_t want, uint32_t *v) {
    for (int i = 0; i < s->fields; i++) {
        const uint8_t *f = s->field + 3 * i;
        if (f[0] == want && f[1] == 4) {
            *v = number(message, 4, s->big);
            return *v != 0xFFFFFFFF;
        }
        message += f[1];
    }
    return false;
}

/* How far the average of n may be off by chance, 19 times in 20, in SDs (of n - 1) of it: Student's t */
static double student(int n) {
    static const float T[] = {12.706f, 4.303f, 3.182f, 2.776f, 2.571f, 2.447f, 2.365f, 2.306f, 2.262f, 2.228f,
                              2.201f, 2.179f, 2.160f, 2.145f, 2.131f, 2.120f, 2.110f, 2.101f, 2.093f, 2.086f,
                              2.080f, 2.074f, 2.069f, 2.064f, 2.060f, 2.056f, 2.052f, 2.048f, 2.045f, 2.042f};
    const int free = n - 1, known = (int)(sizeof T / sizeof T[0]);
    return free <= known ? T[free - 1] : 1.960 + 2.5 / free;
}

typedef struct {
    double mean, squares;                       /* of the shots so far (Welford) */
} sum_t;

static void shot(xero_session_t *s, sum_t *sum, double ms, bool timed, int64_t when) {
    s->when = timed && (s->when == 0 || when < s->when) ? when : s->when;
    s->slowest = s->shots == 0 || ms < s->slowest ? (float)ms : s->slowest;
    s->fastest = s->shots == 0 || ms > s->fastest ? (float)ms : s->fastest;
    if (s->shots < XERO_SHOTS_KEPT) {
        s->speed[s->shots] = (float)ms;
    }
    s->shots++;
    const double off = ms - sum->mean;
    sum->mean += off / s->shots;
    sum->squares += off * (ms - sum->mean);
}

xero_file_state_t xero_session_read(const uint8_t *file, size_t n, xero_session_t *s) {
    shape_t shapes[16] = {0};
    sum_t sum = {0};
    uint32_t time = 0;                          /* the last one said, which a short header counts on from */
    memset(s, 0, sizeof *s);
    if (n < 14 || file[0] < 12 || memcmp(file + 8, ".FIT", 4) != 0 || xero_crc(file, n) != 0) {
        return XERO_FILE_DAMAGED;
    }
    const uint64_t end = file[0] + get_le(file + 4, 4);
    if (end + 2 != n) {
        return XERO_FILE_DAMAGED;
    }
    for (size_t i = file[0]; i < end;) {
        const uint8_t head = file[i++];
        const bool brief = (head & 0x80) != 0;  /* a message with its time in its header */
        shape_t *d = &shapes[brief ? head >> 5 & 3 : head & 15];
        if (!brief && (head & 0x40) != 0) {
            if (end - i < 5) {
                return XERO_FILE_DAMAGED;
            }
            const bool big = file[i + 1] != 0;
            *d = (shape_t){.big = big, .message = (uint16_t)number(file + i + 2, 2, big), .fields = file[i + 4]};
            i += 5;
            const bool more = (head & 0x20) != 0;               /* fields of an app's own after them, passed over */
            if (end - i < (uint64_t)3 * d->fields + more) {
                return XERO_FILE_DAMAGED;
            }
            d->field = file + i;
            d->size = 1;                        /* its header's byte, so a message with no fields has a size too */
            for (int k = 0; k < d->fields; k++) {
                d->size += d->field[3 * k + 1];
            }
            i += (size_t)3 * d->fields;
            if (more) {
                const uint8_t extra = file[i++];
                if (end - i < (uint64_t)3 * extra) {
                    return XERO_FILE_DAMAGED;
                }
                for (int k = 0; k < extra; k++) {
                    d->size += file[i + 3 * (size_t)k + 1];
                }
                i += (size_t)3 * extra;
            }
            continue;
        }
        if (d->size == 0 || end - i < d->size - 1) {
            return XERO_FILE_DAMAGED;
        }
        uint32_t v;
        bool timed = false;
        if (brief) {
            time += ((head & 31) - time) & 31;
            timed = time != 0;
        } else if (field32(d, file + i, SHOT_WHEN, &v)) {
            time = v;
            timed = true;
        }
        if (d->message == SHOT && field32(d, file + i, SHOT_SPEED, &v) && v > 0) {
            shot(s, &sum, v / 1000.0, timed, (int64_t)time + FIT_EPOCH);
        }
        i += d->size - 1;
    }
    if (s->shots == 0) {
        return XERO_FILE_EMPTY;
    }
    s->average = (float)sum.mean;
    s->sd = (float)sqrt(sum.squares / s->shots);
    if (s->shots > 1) {
        const double chance = student(s->shots) * sqrt(sum.squares / (s->shots - 1) / s->shots);
        s->sure = (float)fmax(chance, ACCURACY * sum.mean);
    }
    return XERO_FILE_OK;
}
