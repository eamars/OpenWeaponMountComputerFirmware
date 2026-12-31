#include "gnss_receiver.h"

#include <string.h>

/* One message at a time: b5 62, class, id, length (2), what it says, checksum (2) */
#define SAYS_MAX 1200                       /* 99 satellites in one NAV-SAT */

static uint16_t u16(const uint8_t *p) {
    return (uint16_t)(p[0] | p[1] << 8);
}

static uint32_t u32(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int32_t i32(const uint8_t *p) {
    return (int32_t)u32(p);
}

static void fix_says(gnss_receiver_t *now, const uint8_t *p) {
    now->fixes++;
    now->fix = p[20];
    now->fix_ok = (p[21] & 1) != 0 && (p[78] & 1) == 0;
    now->used = p[23];
    now->longitude_deg = i32(p + 24) * 1e-7;
    now->latitude_deg = i32(p + 28) * 1e-7;
    now->height_m = i32(p + 36) / 1000.0;
    now->error_m = u32(p + 40) / 1000.0;
    now->time_known = (p[11] & 7) == 7;     /* date, time, and the whole seconds settled */
    now->year = u16(p + 4);
    now->month = p[6];
    now->day = p[7];
    now->hour = p[8];
    now->minute = p[9];
    now->second = p[10];
}

static void satellites_say(gnss_receiver_t *now, const uint8_t *p, size_t n) {
    now->seen = 0;
    memset(now->strongest, 0, sizeof now->strongest);
    for (size_t at = 8; at + 12 <= n && at < 8 + 12u * p[5]; at += 12) {
        int cno = p[at + 2];
        now->seen += cno > 0;
        for (int i = 0; i < GNSS_STRONGEST; i++) {
            if (cno > now->strongest[i]) {
                const int was = now->strongest[i];
                now->strongest[i] = cno;
                cno = was;
            }
        }
    }
}

static bool says(gnss_receiver_t *now, uint8_t cls, uint8_t id, const uint8_t *p, size_t n) {
    now->messages++;
    if (cls == 0x01 && id == 0x07 && n >= 92) {
        fix_says(now, p);
        return true;
    }
    if (cls == 0x01 && id == 0x35 && n >= 8) {
        satellites_say(now, p, n);
    } else if (cls == 0x01 && id == 0x03 && n >= 16) {
        now->spoofing = p[7] >> 3 & 3;
    } else if (cls == 0x0a && id == 0x38 && n >= 28) {
        now->jamming = p[5] & 3;
        now->antenna = p[6];
        now->noise = u16(p + 16);
        now->gain = u16(p + 18);
    } else if (cls == 0x0a && id == 0x04 && n >= 30) {
        memcpy(now->version, p, 30);
        now->version[30] = 0;
    }
    return false;
}

bool gnss_receiver_take(gnss_receiver_t *now, const uint8_t *data, size_t n) {
    static uint8_t head[4], body[SAYS_MAX];
    static size_t at, len;
    static uint8_t a, b, end_a;
    bool fixed = false;
    now->bytes += (unsigned)n;
    for (size_t i = 0; i < n; i++) {
        const uint8_t c = data[i];
        if (at < 2) {
            at = c == (at ? 0x62 : 0xb5) ? at + 1 : c == 0xb5;
            a = b = 0;
            continue;
        }
        if (at < 6 + len || at < 6) {
            a = (uint8_t)(a + c);
            b = (uint8_t)(b + a);
        }
        if (at < 6) {
            head[at - 2] = c;
            len = at == 5 ? u16(head + 2) : 0;
            at = len > SAYS_MAX ? 0 : at + 1;   /* not a length of any message asked for: look on */
            len = at ? len : 0;
        } else if (at < 6 + len) {
            body[at++ - 6] = c;
        } else if (at == 6 + len) {
            end_a = c;
            at++;
        } else {
            if (end_a == a && c == b) {
                fixed |= says(now, head[0], head[1], body, len);
            } else {
                now->bad++;
            }
            at = len = 0;
        }
    }
    return fixed;
}

bool gnss_receiver_good(const gnss_receiver_t *now) {
    return now->fix == 3 && now->fix_ok && now->error_m < GNSS_GOOD_M && now->used >= GNSS_GOOD_USED &&
           now->jamming < 3 && now->spoofing < 2;
}

int64_t gnss_receiver_utc(const gnss_receiver_t *now) {
    const int y = now->year - (now->month <= 2);        /* a year from March, its leap day last */
    const int day = (153 * (now->month + (now->month > 2 ? -3 : 9)) + 2) / 5 + now->day - 1;
    const int64_t days = 365LL * y + y / 4 - y / 100 + y / 400 + day - 719468;
    return days * 86400 + now->hour * 3600 + now->minute * 60 + now->second;
}

static size_t message(uint8_t *out, uint8_t cls, uint8_t id, const uint8_t *p, size_t n) {
    const uint8_t head[6] = {0xb5, 0x62, cls, id, (uint8_t)n, (uint8_t)(n >> 8)};
    memcpy(out, head, 6);
    memcpy(out + 6, p, n);
    uint8_t a = 0, b = 0;
    for (size_t i = 2; i < 6 + n; i++) {
        a = (uint8_t)(a + out[i]);
        b = (uint8_t)(b + a);
    }
    out[6 + n] = a;
    out[7 + n] = b;
    return n + 8;
}

size_t gnss_receiver_ask_version(uint8_t *out) {
    return message(out, 0x0a, 0x04, NULL, 0);
}

size_t gnss_receiver_set_up(uint8_t *out) {
    static const struct {
        uint32_t key;
        uint8_t value;
    } SET[] = {
        {0x10740002, 0},                    /* CFG-UART1OUTPROT-NMEA */
        {0x20910007, 1},                    /* CFG-MSGOUT-UBX_NAV_PVT_UART1, each fix */
        {0x2091001b, 5},                    /* ..NAV_STATUS, for spoofing */
        {0x20910016, 5},                    /* ..NAV_SAT */
        {0x2091035a, 5},                    /* ..MON_RF */
    };
    uint8_t p[4 + 5 * 5] = {0, 1};          /* version 0; into its RAM */
    for (int i = 0; i < 5; i++) {
        uint8_t *q = p + 4 + 5 * i;
        for (int j = 0; j < 4; j++) {
            q[j] = (uint8_t)(SET[i].key >> 8 * j);
        }
        q[4] = SET[i].value;
    }
    return message(out, 0x06, 0x8a, p, sizeof p);
}

size_t gnss_receiver_sleep(uint8_t *out) {
    /* UBX-RXM-PMREQ: for ever, backup, woken by its serial line */
    const uint8_t p[16] = {[8] = 2, [12] = 8};
    return message(out, 0x02, 0x41, p, sizeof p);
}
