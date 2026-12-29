#include "pretend_xero.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* ---- bytes ----------------------------------------------------------------------------------------------------------- */

/* The CRC-16 the long way, a bit at a time, so the station's table is held to something else than itself */
static uint16_t crc_of(const uint8_t *d, size_t n) {
    uint16_t c = 0;
    while (n--) {
        c ^= *d++;
        for (int i = 0; i < 8; i++) {
            c = c & 1 ? (c >> 1) ^ 0xA001 : c >> 1;
        }
    }
    return c;
}

static void put(uint8_t *at, uint64_t v, int n, bool big) {
    for (int i = 0; i < n; i++) {
        at[big ? n - 1 - i : i] = (uint8_t)(v >> (8 * i));
    }
}

static uint64_t le(const uint8_t *at, int n) {
    uint64_t v = 0;
    while (n--) {
        v = v << 8 | at[n];
    }
    return v;
}

/* ---- a session's file --------------------------------------------------------------------------------------------------- */

static made_t *s_f;
static bool s_big;

static void u8(uint8_t v) {
    s_f->d[s_f->n++] = v;
}

static void num(uint64_t v, int n) {
    put(s_f->d + s_f->n, v, n, s_big);
    s_f->n += (size_t)n;
}

/* A definition: `fields` of number, size, type; `extra` bytes of an app's own field after them */
static void define(int local, uint16_t message, const uint8_t *fields, int count, int extra) {
    u8((uint8_t)(0x40 | (extra ? 0x20 : 0) | local));
    u8(0);
    u8(s_big);
    num(message, 2);
    u8((uint8_t)count);
    memcpy(s_f->d + s_f->n, fields, (size_t)count * 3);
    s_f->n += (size_t)count * 3;
    if (extra) {
        u8(1);
        u8(0);
        u8((uint8_t)extra);
        u8(0);
    }
}

void seal_file(made_t *f) {
    put(f->d + 4, f->n - 16, 4, false);
    put(f->d + 12, crc_of(f->d, 12), 2, false);
    put(f->d + f->n - 2, crc_of(f->d, f->n - 2), 2, false);
}

void make_file(made_t *f, writing_t how, int64_t when, const uint32_t *speeds, int shots) {
    static const uint8_t HEAD[14] = {14, 0x20, 0, 0, 0, 0, 0, 0, '.', 'F', 'I', 'T', 0, 0};
    static const uint8_t ID[] = {3, 4, 140, 4, 4, 134, 1, 2, 132, 2, 2, 132, 0, 1, 0};
    static const uint8_t SESSION[] = {253, 4, 134, 0, 4, 134, 1, 4, 134, 2, 4, 134, 5, 4, 134, 6, 4, 134, 3, 2, 132, 4, 1, 0};
    static const uint8_t SHOT[] = {253, 4, 134, 0, 4, 134, 1, 2, 132}, BRIEF[] = {1, 2, 132, 0, 4, 134};
    const uint32_t t = (uint32_t)(when - 631065600);
    const bool brief = how == SHORT_HEADERS;
    const int extra = how == MORE_FIELDS ? 5 : 0;
    memset(f, 0, sizeof *f);
    s_f = f;
    s_big = how == BIG_ENDIAN;
    memcpy(f->d, HEAD, sizeof HEAD);
    f->n = sizeof HEAD;
    define(0, 0, ID, 5, 0);
    u8(0);
    num(1234567, 4);                            /* a serial number: nobody's */
    num(t, 4);
    num(1, 2);
    num(4053, 2);
    u8(54);
    define(3, 387, SESSION, 8, 0);
    u8(3);
    num(t - 3, 4);                              /* its own time: near the first shot's, and not it */
    num(1, 4);
    num(2, 4);
    num(3, 4);
    num(0, 4);
    num(99999, 4);
    num((uint64_t)shots, 2);
    u8(1);
    if (brief) {
        define(2, 388, BRIEF, 2, 0);
    } else {
        define(4, 388, SHOT, 3, extra);
    }
    for (int i = 0; i < shots; i++) {
        const uint32_t at = t + 7 * (uint32_t)i;
        if (brief) {
            u8((uint8_t)(0x80 | 2 << 5 | (at & 31)));
        } else {
            u8(4);
            num(at, 4);
        }
        if (brief) {
            num((uint64_t)i + 1, 2);
        }
        num(speeds[i], 4);
        if (!brief) {
            num((uint64_t)i + (i > 2 ? 2 : 1), 2);
        }
        for (int k = 0; k < extra; k++) {
            u8((uint8_t)(200 + k));
        }
    }
    f->n += 2;
    seal_file(f);
}

/* ---- the Xero ---------------------------------------------------------------------------------------------------------- */

#define TALK 7

static struct {
    pretend_t *p;
    uint32_t ms;
    int out, in;                                /* packets given to the station, of those waiting */
    struct {
        uint16_t n;
        uint8_t d[XERO_PACKET_MAX];
    } wait[8000];
    uint8_t frame[1400];
    size_t n_frame;
    int file, channel, last;                    /* on its way: the file (from 0; -1 none), its channel, its last packet's number */
    int greeted;
    uint16_t request;
} s;

static void wrong(const char *fmt, ...) {
    if (s.p->wrong[0] == '\0') {
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(s.p->wrong, sizeof s.p->wrong, fmt, ap);
        va_end(ap);
    }
}

static void give(const uint8_t *d, size_t n) {
    if (s.in < (int)(sizeof s.wait / sizeof s.wait[0])) {
        s.wait[s.in].n = (uint16_t)n;
        memcpy(s.wait[s.in++].d, d, n);
    } else {
        wrong("the check's own queue is full");
    }
}

static void tell(uint16_t type, int transaction, const uint8_t *body, size_t n) {
    uint8_t raw[1100], coded[1200], slice[XERO_PACKET_MAX];
    put(raw, n + 6, 2, false);
    put(raw + 2, type, 2, false);
    if (transaction >= 0) {
        raw[2] = (uint8_t)(type - 5000);
        raw[3] = (uint8_t)(0x80 | transaction);
    }
    memcpy(raw + 4, body, n);
    put(raw + 4 + n, crc_of(raw, n + 4), 2, false);
    n += 6;
    /* COBS: each run up to a zero (or 254 long) behind its length */
    size_t c = 1;
    coded[0] = 0;
    for (size_t i = 0;;) {
        size_t run = 0;
        while (i + run < n && raw[i + run] != 0 && run < 254) {
            run++;
        }
        coded[c++] = (uint8_t)(run + 1);
        memcpy(coded + c, raw + i, run);
        c += run;
        i += run;
        if (i >= n) {
            break;
        }
        if (run < 254) {
            i++;                                /* the zero */
            if (i == n) {
                coded[c++] = 1;                 /* a zero at the very end has an empty run after it */
                break;
            }
        }
    }
    coded[c++] = 0;
    for (size_t i = 0; i < c; i += s.p->packet - 1) {
        const size_t part = c - i < s.p->packet - 1 ? c - i : s.p->packet - 1;
        slice[0] = TALK;
        memcpy(slice + 1, coded + i, part);
        give(slice, part + 1);
    }
}

typedef struct {
    size_t n;
    uint8_t d[8000];
} pb_t;

static void pb_num(pb_t *b, uint64_t v) {
    do {
        b->d[b->n++] = (uint8_t)((v & 0x7F) | (v > 0x7F ? 0x80 : 0));
        v >>= 7;
    } while (v);
}

static void pb_value(pb_t *b, int field, uint64_t v) {
    pb_num(b, (uint64_t)field << 3);
    pb_num(b, v);
}

static void pb_fixed(pb_t *b, int field, uint64_t v) {
    pb_num(b, (uint64_t)field << 3 | 1);
    put(b->d + b->n, v, 8, false);
    b->n += 8;
}

static void pb_in(pb_t *b, int field, const uint8_t *d, size_t n) {
    pb_num(b, (uint64_t)field << 3 | 2);
    pb_num(b, n);
    memcpy(b->d + b->n, d, n);
    b->n += n;
}

/* A FileAccess message in slices of at most 300 bytes */
static void files_say(uint16_t type, uint16_t request, int field, const pb_t *m) {
    static pb_t inner, all;
    inner.n = all.n = 0;
    pb_in(&inner, field, m->d, m->n);
    pb_in(&all, 43, inner.d, inner.n);
    for (size_t at = 0; at < all.n; at += 300) {
        const size_t part = all.n - at < 300 ? all.n - at : 300;
        uint8_t body[314];
        put(body, request, 2, false);
        put(body + 2, at, 4, false);
        put(body + 6, all.n, 4, false);
        put(body + 10, part, 4, false);
        memcpy(body + 14, all.d + at, part);
        tell(type, -1, body, part + 14);
    }
}

/* Its ids as a real one's: a time that is an hour off in the high half, file numbers that count down below it */
static uint64_t most_of(int file) {
    return (uint64_t)(1100000000u + 1000u * (uint32_t)((file * 7) % s.p->n)) << 32 | (uint32_t)(100 - file);
}

static uint64_t least_of(int file) {
    return 0xABCD000000000000ull | s.p->files[file].n;
}

static void list(uint16_t request) {
    static pb_t reply;
    reply.n = 0;
    pb_value(&reply, 1, 0);
    for (int i = 0; i < s.p->n; i++) {
        static pb_t id, item;
        id.n = item.n = 0;
        pb_fixed(&id, 1, most_of(i));
        pb_fixed(&id, 2, least_of(i));
        pb_in(&item, 1, id.d, id.n);
        pb_value(&item, 3, s.p->files[i].n);
        pb_value(&item, 5, 17);                 /* a field the station has no use for */
        pb_in(&reply, 4, item.d, item.n);
    }
    pb_value(&reply, 3, 99);
    files_say(5044, request, 10, &reply);
    s.p->listed++;
}

static void pull(uint16_t request, const uint8_t *q, size_t n) {
    static pb_t reply;
    reply.n = 0;
    s.file = -1;
    for (int i = 0; i < s.p->n && n == 33; i++) {
        if (le(q + 10, 8) == most_of(i) && le(q + 19, 8) == least_of(i)) {
            s.file = i;
        }
    }
    if (s.file < 0) {
        wrong("a pull of no file on the list");
    }
    if (s.file < 0 || s.file + 1 == s.p->refuses) {
        pb_value(&reply, 1, 3);
    } else {
        pb_value(&reply, 1, 0);
        pb_value(&reply, 3, 70000u + (uint32_t)s.file);
    }
    files_say(5044, request, 2, &reply);
    s.p->pulled++;
}

static void message(uint16_t type, int transaction, const uint8_t *p, size_t n) {
    static const uint8_t LIST[] = {0xDA, 0x02, 0x13, 0x4A, 0x11, 0x32, 0x0F, 0x08, 0x00, 0x12, 0x0B,
                                   'F', 'I', 'T', '_', 'T', 'Y', 'P', 'E', '_', '5', '4'};
    if (type == 5000 && n >= 3) {
        const uint16_t to = (uint16_t)le(p, 2);
        if (p[2] != 0) {
            wrong("it did not take message %u", to);
        }
        if (to == 5024) {                       /* introduced: now what the Xero can do */
            const uint8_t can[] = {13, 1, 0, 0, 0, 0, 0, 0, 0, 0x80, 0x10, 0x02, 0x04, 0x82};
            if (n < 20 || le(p + 3, 2) != 150 || p[n - 1] != 1) {
                wrong("an introduction of %u bytes", (unsigned)n);
            }
            tell(5050, -1, can, sizeof can);
        }
    } else if (type == 5050 && n == 19 && p[0] == 18) {
        const uint8_t ok[] = {0xBA, 0x13, 0};
        tell(5000, transaction, ok, sizeof ok);
        s.greeted++;
    } else if (type == 5043 && n >= 14) {
        uint8_t ok[11] = {0xB3, 0x13, 0};
        const size_t size = (size_t)le(p + 10, 4);
        memcpy(ok + 3, p, 6);
        if (le(p + 2, 4) != 0 || le(p + 6, 4) != size || size != n - 14 || !s.greeted) {
            wrong("a question out of shape, or before the opening");
            return;
        }
        tell(5000, transaction, ok, sizeof ok);
        s.request = (uint16_t)le(p, 2);
        if (size == sizeof LIST && memcmp(p + 14, LIST, size) == 0) {
            list(s.request);
        } else if (size == 33 && p[14] == 0xDA && p[15] == 0x02 && p[17] == 0x0A) {
            pull(s.request, p + 14, size);
        } else {
            wrong("a question that is neither list nor pull, field %u", p[17] >> 3);
        }
    } else if (type == 5044 && n == 20 && p[14] == 0xDA && p[17] == 0xAA && p[18] == 0x01 && p[19] == 0) {
        s.file = -1;                            /* it has heard the file is over */
    } else {
        wrong("message %u of %u bytes", type, (unsigned)n);
    }
}

static void framed(void) {
    uint8_t raw[1400];
    size_t n = 0;
    for (size_t i = 0; i < s.n_frame;) {
        const size_t run = s.frame[i++];
        for (size_t k = 1; k < run && i < s.n_frame; k++) {
            raw[n++] = s.frame[i++];
        }
        if (run < 255 && i < s.n_frame) {
            raw[n++] = 0;
        }
    }
    if (n < 6 || le(raw, 2) != n || le(raw + n - 2, 2) != crc_of(raw, n - 2)) {
        wrong("a damaged message of %u bytes", (unsigned)n);
        return;
    }
    const bool brief = (raw[3] & 0x80) != 0;
    message(brief ? 5000 + raw[2] : (uint16_t)le(raw + 2, 2), brief ? raw[3] & 31 : -1, raw + 4, n - 6);
}

/* The file in packets, all at once: the station's acknowledgements are held to them as they come */
static void send_file(void) {
    const made_t *f = &s.p->files[s.file];
    uint8_t k[XERO_PACKET_MAX] = {(uint8_t)(0x80 | (s.channel & 7) << 4), 0, 0, 0, 0};
    const size_t room = s.p->packet - 2, n = s.file + 1 == s.p->cuts ? f->n / 2 : f->n;
    int number = 0;
    give(k, 5);
    for (size_t at = 0; at < n; at += room) {
        const size_t part = n - at < room ? n - at : room;
        number++;
        if (s.p->stutters && number % 5 == 0) {                     /* one ahead of its turn, to be dropped */
            uint8_t early[XERO_PACKET_MAX] = {k[0], (uint8_t)((number + 1) & 63), 0xEE, 0xEE};
            give(early, 4);
        }
        k[1] = (uint8_t)(number & 63);
        memcpy(k + 2, f->d + at, part);
        if (s.file + 1 == s.p->spoils && at <= 60 && 60 < at + part) {
            k[2 + 60 - at] ^= 0x10;
        }
        give(k, part + 2);
        if (s.p->stutters && number % 7 == 0) {
            give(k, part + 2);                  /* and one again */
        }
    }
    s.last = number & 63;
}

static void file_over(void) {
    static pb_t m;
    const uint8_t closed[] = {0, 3, 1, 0x0F, 0, 0, 0, 0, 0, 0, 0x18, 0x20, (uint8_t)s.channel, 0};
    give(closed, sizeof closed);
    m.n = 0;
    pb_value(&m, 2, 70000u + (uint32_t)s.file);
    files_say(5043, 900, 5, &m);
}

static bool port_send(void *ctx, const uint8_t *d, size_t n) {
    (void)ctx;
    if (s.p->drops_at && s.out >= s.p->drops_at) {
        return false;
    }
    if (n == 0 || n > s.p->packet) {
        wrong("a packet of %u bytes", (unsigned)n);
    } else if (d[0] == 0 && d[1] == 5) {
        uint8_t r[13] = {0, 6};
        memcpy(r + 2, d + 2, 8);
        if (s.greeted) {
            s.p->closed++;
        }
        give(r, sizeof r);
    } else if (d[0] == 0 && d[1] == 0 && n == 13) {
        uint8_t r[16] = {0, 1};
        memcpy(r + 2, d + 2, 10);
        const uint16_t service = (uint16_t)le(d + 10, 2);
        if (service == 1 && d[12] == 0) {
            uint8_t who[] = {150, 0, 0xD5, 0x0F, 1, 0, 0, 0, 0x4C, 0x01, 0, 4, 1, 'x', 1, 'x', 1, 'x', 0, 0};
            r[13] = TALK;
            give(r, 15);
            tell(5024, -1, who, sizeof who);
        } else if (service == 0x2018 && d[12] == 2 && s.file >= 0) {
            s.channel = 0x80 | (s.channel + 1) % 128;
            r[13] = (uint8_t)s.channel;
            r[14] = 1;
            give(r, 16);
        } else {
            wrong("service %u, or a file's channel with no file asked for", service);
        }
    } else if (d[0] == TALK) {
        for (size_t i = 1; i < n; i++) {
            if (d[i] != 0) {
                s.frame[s.n_frame++] = d[i];
            } else {
                if (s.n_frame) {
                    framed();
                }
                s.n_frame = 0;
            }
        }
    } else if ((d[0] & 0x80) && (d[0] >> 4 & 7) == (s.channel & 7)) {
        if (n == 8 && le(d + 4, 4) == 70000u + (uint32_t)s.file && d[1] == 0 && d[2] == 0 && d[3] == 0) {
            send_file();
        } else if (n != 2) {
            wrong("a file's channel told something else");
        } else if ((((d[0] & 15) << 2 | d[1] >> 6) & 63) == ((s.last + 1) & 63) && s.out == s.in) {
            file_over();                        /* its last packet is acknowledged */
        }
    } else {
        wrong("a packet for channel %u", d[0]);
    }
    return true;
}

static int port_receive(void *ctx, uint8_t data[XERO_PACKET_MAX], uint32_t ms) {
    (void)ctx;
    if (s.p->drops_at && s.out >= s.p->drops_at) {
        return -1;
    }
    if (s.out >= s.in || (s.p->silent_at && s.out >= s.p->silent_at)) {
        s.ms += ms;
        return 0;
    }
    s.ms += 5;
    const int n = s.wait[s.out].n;
    memcpy(data, s.wait[s.out++].d, (size_t)n);
    return n;
}

static uint32_t port_now(void *ctx) {
    (void)ctx;
    return s.ms;
}

void pretend_start(pretend_t *p, xero_port_t *port) {
    memset(&s, 0, sizeof s);
    s.p = p;
    s.file = -1;
    s.ms = 0xFFFFF000u;                         /* so the clock goes round while it is read */
    *port = (xero_port_t){.send = port_send, .receive = port_receive, .now_ms = port_now, .packet = p->packet};
}
