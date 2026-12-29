#include "xero_link.h"

#include <string.h>

#include "xero_bytes.h"

/* The interface document's numbers (its section in brackets) */
#define CLIENT 0x0F01ULL                        /* [3] */
#define CTRL_REGISTER 0
#define CTRL_REGISTERED 1
#define CTRL_CLOSE_ALL 5
#define CTRL_CLOSED_ALL 6
#define SERVICE_TALK 1
#define SERVICE_FILE 0x2018                     /* [9.2] */
#define RELIABLE 2
#define MSG_ANSWER 5000                         /* [5] */
#define MSG_DEVICE 5024
#define MSG_ASK 5043
#define MSG_REPLY 5044
#define MSG_CONFIGURE 5050
#define COMPACT_FROM 150                        /* the protocol's version its short message types came with */
#define PB_FILES 43                             /* [13] */
#define SLICE_HEAD 14                           /* [7] */

#define OPENING_MS 20000
#define TAKEN_MS 10000
#define ANSWER_MS 15000
#define FILE_MS 30000
#define SLICE_MS 100

uint16_t xero_crc(const uint8_t *d, size_t n) {
    static const uint16_t T[16] = {0x0000, 0xCC01, 0xD801, 0x1400, 0xF001, 0x3C00, 0x2800, 0xE401,
                                   0xA001, 0x6C00, 0x7800, 0xB401, 0x5000, 0x9C01, 0x8801, 0x4400};
    uint16_t c = 0;
    while (n--) {
        c = ((c >> 4) & 0xFFF) ^ T[c & 15] ^ T[*d & 15];
        c = ((c >> 4) & 0xFFF) ^ T[c & 15] ^ T[*d++ >> 4];
    }
    return c;
}

/* ---- sending ----------------------------------------------------------------------------------------------------- */

static void send(xero_link_t *x, const uint8_t *d, size_t n) {
    x->gone = x->gone || !x->port->send(x->port->ctx, d, n);
}

/* A message (section 5): its length, its type, what it says, a CRC; coded so no zero is in it (COBS), between zeros, in
 * slices behind its channel's number. transaction -1: the type written out */
static void send_message(xero_link_t *x, uint16_t type, int transaction, const uint8_t *body, size_t n) {
    uint8_t raw[256], coded[sizeof raw + 8], slice[XERO_PACKET_MAX];
    if (n > sizeof raw - 6) {
        return;                                 /* nothing the station says is that long */
    }
    put_le(raw, n + 6, 2);
    if (transaction < 0) {
        put_le(raw + 2, type, 2);
    } else {
        raw[2] = (uint8_t)(type - 5000);
        raw[3] = (uint8_t)(0x80 | transaction);
    }
    if (n > 0) {
        memcpy(raw + 4, body, n);
    }
    put_le(raw + 4 + n, xero_crc(raw, n + 4), 2);
    n += 6;
    size_t c = 0, code;
    coded[c++] = 0;
    code = c++;
    coded[code] = 1;
    for (size_t i = 0; i < n; i++) {
        if (raw[i] != 0) {
            coded[c++] = raw[i];
            coded[code]++;
        }
        if (raw[i] == 0 || (coded[code] == 0xFF && i + 1 < n)) {
            code = c++;
            coded[code] = 1;
        }
    }
    coded[c++] = 0;
    const size_t packet = x->port->packet < sizeof slice ? x->port->packet : sizeof slice;
    for (size_t i = 0; i < c; i += packet - 1) {
        const size_t part = c - i < packet - 1 ? c - i : packet - 1;
        slice[0] = (uint8_t)x->talk;
        memcpy(slice + 1, coded + i, part);
        send(x, slice, part + 1);
    }
}

static void answer_to(xero_link_t *x, uint16_t type, int transaction, const uint8_t *more, size_t n) {
    uint8_t body[128];
    put_le(body, type, 2);
    body[2] = 0;                                /* taken */
    if (n > 0) {
        memcpy(body + 3, more, n);
    }
    send_message(x, MSG_ANSWER, transaction, body, n + 3);
}

static void say(xero_link_t *x, uint16_t type, const uint8_t *body, size_t n) {
    send_message(x, type, x->compact ? x->transaction : -1, body, n);
    x->transaction = (x->transaction + 1) & 31;
}

static void open_channel(xero_link_t *x, uint16_t service, uint8_t flags) {
    uint8_t r[13] = {0, CTRL_REGISTER};
    put_le(r + 2, CLIENT, 8);
    put_le(r + 10, service, 2);
    r[12] = flags;
    send(x, r, sizeof r);
}

static void close_channels(xero_link_t *x) {
    uint8_t c[12] = {0, CTRL_CLOSE_ALL};
    put_le(c + 2, CLIENT, 8);
    send(x, c, sizeof c);
}

/* ---- protobuf messages ---------------------------------------------------------------------------------------------- */

typedef struct {
    const uint8_t *p, *end;
} part_t;

static bool varint(part_t *b, uint64_t *v) {
    *v = 0;
    for (int shift = 0; b->p < b->end && shift < 64; shift += 7) {
        *v |= (uint64_t)(*b->p & 0x7F) << shift;
        if ((*b->p++ & 0x80) == 0) {
            return true;
        }
    }
    return false;
}

/* The next field: its number (0 at the end, or where it makes no sense), and a number's value or the part it holds */
static uint32_t next_field(part_t *b, uint64_t *v, part_t *in) {
    uint64_t tag;
    *in = (part_t){0};
    if (!varint(b, &tag)) {
        return 0;
    }
    const int wire = tag & 7;
    if (wire == 1 || wire == 5) {
        const int size = wire == 1 ? 8 : 4;
        if (b->end - b->p < size) {
            return 0;
        }
        *v = get_le(b->p, size);
        b->p += size;
    } else if ((wire != 0 && wire != 2) || !varint(b, v)) {
        return 0;
    } else if (wire == 2) {
        if ((uint64_t)(b->end - b->p) < *v) {
            return 0;
        }
        *in = (part_t){b->p, b->p + *v};
        b->p += *v;
    }
    return (uint32_t)(tag >> 3);
}

/* What `m` holds in its field `want` */
static bool part_of(part_t m, uint32_t want, part_t *out) {
    uint64_t v;
    part_t in;
    for (uint32_t f; (f = next_field(&m, &v, &in)) != 0;) {
        if (f == want && in.p != NULL) {
            *out = in;
            return true;
        }
    }
    return false;
}

/* ---- what the Xero says ---------------------------------------------------------------------------------------------- */

/* It asks for nothing but one thing the station answers: that a file is over, and how (section 9.2, step 4) */
static void asked(xero_link_t *x, uint16_t request) {
    part_t files, over;
    if (!part_of((part_t){x->theirs, x->theirs + x->in_theirs}, PB_FILES, &files) || !part_of(files, 5, &over)) {
        return;
    }
    static const uint8_t OK[] = {0xDA, 0x02, 0x03, 0xAA, 0x01, 0x00};       /* files: an empty transfer_status_response */
    uint8_t body[SLICE_HEAD + sizeof OK];
    put_le(body, request, 2);
    put_le(body + 2, 0, 4);
    put_le(body + 6, sizeof OK, 4);
    put_le(body + 10, sizeof OK, 4);
    memcpy(body + SLICE_HEAD, OK, sizeof OK);
    say(x, MSG_REPLY, body, sizeof body);
    uint64_t v;
    part_t in;
    for (uint32_t f; (f = next_field(&over, &v, &in)) != 0;) {
        x->failed = x->failed || f == 3;        /* a failure_reason */
    }
    x->ended = true;
}

/* A slice of its question or of its answer to ours (section 7) */
static void sliced(xero_link_t *x, uint16_t type, int transaction, const uint8_t *p, size_t n) {
    const uint16_t request = (uint16_t)get_le(p, 2);
    const size_t offset = (size_t)get_le(p + 2, 4), total = (size_t)get_le(p + 6, 4), size = (size_t)get_le(p + 10, 4);
    const bool reply = type == MSG_REPLY;
    uint8_t *to = reply ? x->answer : x->theirs;
    const size_t room = reply ? sizeof x->answer : sizeof x->theirs;
    size_t *have = reply ? &x->in_answer : &x->in_theirs;
    uint8_t ok[8] = {0};
    put_le(ok, request, 2);
    put_le(ok + 2, offset, 4);
    answer_to(x, type, transaction, ok, sizeof ok);
    if (!reply && offset == 0) {
        *have = 0;
    }
    if (size > n - SLICE_HEAD || total > room || offset != *have || size > total - offset ||
        (reply && request != x->request)) {
        return;                                 /* out of place: the question's time runs out */
    }
    memcpy(to + offset, p + SLICE_HEAD, size);
    *have += size;
    if (*have < total) {
        return;
    }
    if (reply) {
        x->answered = true;
    } else {
        asked(x, request);
    }
}

/* Who the station is (section 6), once the Xero has said who it is */
static void introduce(xero_link_t *x, int transaction, uint16_t version) {
    static const char *const WHO[] = {"OWMC station", "OWMC", "Planning station"};     /* its name, its maker, its model */
    uint8_t h[80];
    size_t n = 12;
    x->compact = version >= COMPACT_FROM;
    put_le(h, x->compact ? 150 : 113, 2);
    put_le(h + 2, 0xFFFF, 2);
    put_le(h + 4, 0xFFFFFFFF, 4);
    put_le(h + 8, 148, 2);
    put_le(h + 10, 0xFFFF, 2);
    for (int i = 0; i < 3; i++) {
        const size_t len = strlen(WHO[i]);
        h[n++] = (uint8_t)len;
        memcpy(h + n, WHO[i], len);
        n += len;
    }
    h[n++] = 1;
    answer_to(x, MSG_DEVICE, transaction, h, n);
}

/* What the station can do (section 6.1); of it, only the file sync (90) is used */
static void declare(xero_link_t *x, int transaction) {
    static const uint8_t CAN[] = {3, 71, 81, 90, 114, 142};
    uint8_t c[19] = {18};
    for (size_t i = 0; i < sizeof CAN; i++) {
        c[1 + CAN[i] / 8] |= (uint8_t)(1 << CAN[i] % 8);
    }
    answer_to(x, MSG_CONFIGURE, transaction, NULL, 0);
    say(x, MSG_CONFIGURE, c, sizeof c);
}

static void message(xero_link_t *x, uint16_t type, int transaction, const uint8_t *p, size_t n) {
    if (type == MSG_ANSWER && n >= 3) {
        const uint16_t to = (uint16_t)get_le(p, 2);
        if (to == MSG_CONFIGURE) {
            x->open = p[2] == 0;
        } else if (to == MSG_ASK) {
            x->refused = p[2] == 0 && n >= 11 ? p[9] | p[10] : p[2];
            x->taken = true;
        }
    } else if (type == MSG_DEVICE && n >= 12) {
        introduce(x, transaction, (uint16_t)get_le(p, 2));
    } else if (type == MSG_CONFIGURE) {
        declare(x, transaction);
    } else if ((type == MSG_ASK || type == MSG_REPLY) && n >= SLICE_HEAD) {
        sliced(x, type, transaction, p, n);
    }
}

/* What stood between two zeros: a whole message, or thrown away */
static void framed(xero_link_t *x) {
    uint8_t *raw = x->packet;
    size_t n = 0, i = 0;
    while (i < x->in_frame) {
        const size_t code = x->frame[i++];
        if (i + code - 1 > x->in_frame || n + code > sizeof x->packet) {
            return;
        }
        memcpy(raw + n, x->frame + i, code - 1);
        n += code - 1;
        i += code - 1;
        if (code < 255 && i < x->in_frame) {
            raw[n++] = 0;
        }
    }
    if (n < 6 || get_le(raw, 2) != n || get_le(raw + n - 2, 2) != xero_crc(raw, n - 2)) {
        return;
    }
    const bool compact = (raw[3] & 0x80) != 0;
    message(x, compact ? 5000 + raw[2] : (uint16_t)get_le(raw + 2, 2), compact ? raw[3] & 31 : -1, raw + 4, n - 6);
}

/* A file's channel (section 3.1): its packets numbered, each acknowledged by the number expected next */
static void piped(xero_link_t *x, const uint8_t *d, size_t n) {
    if (n <= 2) {
        return;                                 /* it only acknowledges */
    }
    const bool in_order = (d[1] & 63) == x->next;
    x->next = in_order ? (x->next + 1) & 63 : x->next;
    const uint8_t ack[2] = {(uint8_t)(0x80 | (x->pipe & 7) << 4 | x->next >> 2), (uint8_t)((x->next & 3) << 6)};
    send(x, ack, sizeof ack);
    if (!in_order) {
        return;
    }
    if (!x->begun) {                            /* the first says whether it will send the file */
        x->begun = true;
        x->failed = x->failed || n < 5 || d[3] != 0 || d[4] != 0;
    } else if (n - 2 <= sizeof x->file - x->in_file) {
        memcpy(x->file + x->in_file, d + 2, n - 2);
        x->in_file += n - 2;
    } else {
        x->failed = true;
    }
}

static void control(xero_link_t *x, const uint8_t *d, size_t n) {
    if (n >= 2 && d[1] == CTRL_CLOSED_ALL && x->talk < 0) {
        open_channel(x, SERVICE_TALK, 0);
    } else if (n >= 13 && d[1] == CTRL_REGISTERED) {
        const bool given = d[12] == 0 && n >= 15;
        if (get_le(d + 10, 2) == SERVICE_TALK) {
            x->talk = given ? d[13] : -1;
        } else {
            x->pipe = given && (d[14] & 1) ? d[13] : -1;
            x->next = 0;
            x->piped = true;
        }
    }
}

static void take(xero_link_t *x, const uint8_t *d, size_t n) {
    if (d[0] == 0) {
        control(x, d, n);
    } else if (x->pipe >= 0 && (d[0] & 0x80) && (d[0] >> 4 & 7) == (x->pipe & 7)) {
        piped(x, d, n);
    } else if (d[0] == x->talk) {
        for (size_t i = 1; i < n; i++) {
            if (d[i] == 0) {
                framed(x);
                x->in_frame = 0;
            } else if (x->in_frame < sizeof x->frame) {
                x->frame[x->in_frame++] = d[i];
            }
        }
    }
}

/* ---- asking ----------------------------------------------------------------------------------------------------------- */

/* Its packets taken as they come, until `done` */
static xero_result_t until(xero_link_t *x, const bool *done, uint32_t ms) {
    uint8_t d[XERO_PACKET_MAX];
    const uint32_t start = x->port->now_ms(x->port->ctx);
    while (!*done && !x->gone) {
        if (x->port->now_ms(x->port->ctx) - start >= ms) {
            return XERO_SILENT;
        }
        const int n = x->port->receive(x->port->ctx, d, SLICE_MS);
        if (n > 0) {
            take(x, d, (size_t)n);
        }
        x->gone = x->gone || n < 0;
    }
    return *done ? XERO_OK : XERO_LOST;
}

/* A question, and the answer to it whole (section 7): what it says about files, in *said */
static xero_result_t question(xero_link_t *x, const uint8_t *q, size_t n, uint32_t which, part_t *said) {
    uint8_t body[SLICE_HEAD + 40];
    if (n > sizeof body - SLICE_HEAD) {
        return XERO_REFUSED;
    }
    x->request = x->request % 0xFFFF + 1;
    x->taken = x->answered = false;
    x->in_answer = 0;
    put_le(body, x->request, 2);
    put_le(body + 2, 0, 4);
    put_le(body + 6, n, 4);
    put_le(body + 10, n, 4);
    memcpy(body + SLICE_HEAD, q, n);
    say(x, MSG_ASK, body, n + SLICE_HEAD);
    xero_result_t r = until(x, &x->taken, TAKEN_MS);
    if (r != XERO_OK || x->refused != 0) {
        return r != XERO_OK ? r : XERO_REFUSED;
    }
    r = until(x, &x->answered, ANSWER_MS);
    if (r != XERO_OK) {
        return r;
    }
    part_t files;
    return part_of((part_t){x->answer, x->answer + x->in_answer}, PB_FILES, &files) && part_of(files, which, said) ?
               XERO_OK :
               XERO_REFUSED;
}

xero_result_t xero_open(xero_link_t *x, const xero_port_t *port) {
    memset(x, 0, sizeof *x);
    x->port = port;
    x->talk = x->pipe = -1;
    close_channels(x);                          /* what a connection before may have left */
    return until(x, &x->open, OPENING_MS);
}

xero_result_t xero_list(xero_link_t *x, xero_file_t files[XERO_FILES_MAX], int *n) {
    /* files: item_list_request: included_data_types: a GDXML_DATA_TYPE of this name (section 9.1) */
    static const uint8_t LIST[] = {0xDA, 0x02, 0x13, 0x4A, 0x11, 0x32, 0x0F, 0x08, 0x00, 0x12, 0x0B,
                                   'F', 'I', 'T', '_', 'T', 'Y', 'P', 'E', '_', '5', '4'};
    part_t m, in;
    uint64_t v;
    *n = 0;
    const xero_result_t r = question(x, LIST, sizeof LIST, 10, &m);
    if (r != XERO_OK) {
        return r;
    }
    for (uint32_t f; (f = next_field(&m, &v, &in)) != 0;) {
        if (f == 1 && v != 0) {
            return XERO_REFUSED;
        }
        if (f != 4 || in.p == NULL || *n >= XERO_FILES_MAX) {
            continue;
        }
        xero_file_t file = {0};
        part_t item = in, id = {0};
        for (uint32_t g; (g = next_field(&item, &v, &in)) != 0;) {
            id = g == 1 ? in : id;
            file.size = g == 3 ? (uint32_t)v : file.size;
        }
        for (uint32_t g; (g = next_field(&id, &v, &in)) != 0;) {
            file.most = g == 1 ? v : file.most;
            file.least = g == 2 ? v : file.least;
        }
        /* The newest first: the time in its id, right to the hour, which moves for all of them alike */
        int at = (*n)++;
        for (; at > 0 && files[at - 1].most >> 32 < file.most >> 32; at--) {
            files[at] = files[at - 1];
        }
        files[at] = file;
    }
    return XERO_OK;
}

xero_result_t xero_read(xero_link_t *x, const xero_file_t *file) {
    /* files: pull_item_request: its id (two fixed64), priority 30, from byte 0, over a channel of its own */
    static const uint8_t REST[] = {0x10, 0x1E, 0x18, 0x00, 0x20, 0x00};
    uint8_t q[33] = {0xDA, 0x02, 0x1E, 0x0A, 0x1C, 0x0A, 0x14, 0x0A, 0x12, 0x09};
    put_le(q + 10, file->most, 8);
    q[18] = 0x11;
    put_le(q + 19, file->least, 8);
    memcpy(q + 27, REST, sizeof REST);
    part_t m, in;
    uint64_t v, transfer = 0;
    bool granted = false;
    xero_result_t r = question(x, q, sizeof q, 2, &m);
    if (r != XERO_OK) {
        return r;
    }
    for (uint32_t f; (f = next_field(&m, &v, &in)) != 0;) {
        if (f == 1 && v != 0) {
            return XERO_REFUSED;
        }
        granted = granted || f == 3;
        transfer = f == 3 ? v : transfer;
    }
    if (!granted) {
        return XERO_REFUSED;
    }
    x->pipe = -1;
    x->piped = x->begun = x->ended = x->failed = false;
    x->in_file = 0;
    open_channel(x, SERVICE_FILE, RELIABLE);
    r = until(x, &x->piped, TAKEN_MS);
    if (r != XERO_OK || x->pipe < 0) {
        return r != XERO_OK ? r : XERO_REFUSED;
    }
    uint8_t begin[8] = {(uint8_t)(0x80 | (x->pipe & 7) << 4)};     /* its first packet: configure, read, this transfer */
    put_le(begin + 4, transfer, 4);
    send(x, begin, sizeof begin);
    r = until(x, &x->begun, TAKEN_MS);
    if (r == XERO_OK && !x->failed) {
        r = until(x, &x->ended, FILE_MS);
    }
    x->pipe = -1;
    return r != XERO_OK ? r : x->failed || x->in_file != file->size ? XERO_DAMAGED : XERO_OK;
}

void xero_close(xero_link_t *x) {
    if (!x->gone) {
        close_channels(x);
    }
}
