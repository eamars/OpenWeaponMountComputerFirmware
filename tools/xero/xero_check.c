/*
 * The station's own code for the Garmin Xero on a PC (ADR-040): its files read, made-up ones, good and bad, and its protocol
 * against a pretend Xero.
 *
 *   xero_check                  every rule; the exit code is how many fail
 *   xero_check file <f>...      what the station makes of a session's file, a line each: its first shot's time (seconds since
 *                               1970 UTC), its shots, average, SD, slowest, fastest, and what the average is sure to
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pretend_xero.h"
#include "xero_link.h"
#include "xero_session.h"

#define WHEN 1767000000                         /* 2025-12-29, 09:20 UTC */

static int s_failed;

static void check(bool ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    s_failed += !ok;
}

static bool near(double a, double b, double by) {
    return fabs(a - b) <= by;
}

/* n speeds about 313 m/s, in thousandths */
static void speeds_of(uint32_t *v, int n, unsigned seed) {
    srand(seed);
    for (int i = 0; i < n; i++) {
        v[i] = 309000 + (uint32_t)(rand() % 8000);
    }
}

/* ---- files ----------------------------------------------------------------------------------------------------------- */

/* The file says what its shots do, worked out here the plain way */
static bool as_its_shots(const made_t *f, const uint32_t *v, int n) {
    static xero_session_t s;
    double sum = 0, off = 0, lo = v[0], hi = v[0];
    for (int i = 0; i < n; i++) {
        sum += v[i] / 1000.0;
        lo = v[i] < lo ? v[i] : lo;
        hi = v[i] > hi ? v[i] : hi;
    }
    const double mean = sum / n;
    for (int i = 0; i < n; i++) {
        off += (v[i] / 1000.0 - mean) * (v[i] / 1000.0 - mean);
    }
    bool ok = xero_session_read(f->d, f->n, &s) == XERO_FILE_OK && s.when == WHEN && s.shots == n;
    ok = ok && near(s.average, mean, 1e-4) && near(s.sd, sqrt(off / n), 1e-4) && near(s.slowest, lo / 1000, 1e-4) &&
         near(s.fastest, hi / 1000, 1e-4);
    for (int i = 0; i < n && i < XERO_SHOTS_KEPT; i++) {
        ok = ok && near(s.speed[i], v[i] / 1000.0, 1e-4);
    }
    return ok;
}

static xero_file_state_t state_of(const made_t *f) {
    static xero_session_t s;
    return xero_session_read(f->d, f->n, &s);
}

static void files(void) {
    static made_t f, g;
    static xero_session_t s;
    static uint32_t v[1400];
    static const int COUNTS[] = {1, 2, 5, 20, 100, 250, 1400};
    static const struct {
        writing_t how;
        const char *what;
    } HOWS[] = {{AS_THE_XERO, "sessions of 1 to 1400 shots: average, SD, slowest, fastest and each shot"},
                {BIG_ENDIAN, "the same in a file with its high bytes first"},
                {SHORT_HEADERS, "the same with times in the messages' headers"},
                {MORE_FIELDS, "the same with fields the station does not know"}};
    for (size_t h = 0; h < sizeof HOWS / sizeof HOWS[0]; h++) {
        bool ok = true;
        for (size_t c = 0; c < sizeof COUNTS / sizeof COUNTS[0]; c++) {
            const int n = HOWS[h].how == MORE_FIELDS && COUNTS[c] > 900 ? 900 : COUNTS[c];
            speeds_of(v, n, (unsigned)c + 1);
            make_file(&f, HOWS[h].how, WHEN, v, n);
            ok = ok && as_its_shots(&f, v, n);
        }
        check(ok, HOWS[h].what);
    }

    /* What the average is sure to. SD 1.5 m/s (of n - 1) in 5, 10 and 20 shots: 1.9, 1.1 and 0.7 m/s (the ADR's table) */
    bool ok = true;
    static const struct {
        int n;
        double sure;
    } SURE[] = {{5, 1.862}, {10, 1.073}, {20, 0.702}};
    for (int k = 0; k < 3; k++) {
        const int n = SURE[k].n;
        const double each = 1.5 * sqrt((n - 1.0) / (n - n % 2));     /* half above, half below; an odd one in the middle */
        for (int i = 0; i < n; i++) {
            const int side = i == n - 1 && n % 2 ? 0 : i % 2 ? 1 : -1;
            v[i] = (uint32_t)lround(313000 + 1000 * each * side);
        }
        make_file(&f, AS_THE_XERO, WHEN, v, n);
        ok = ok && xero_session_read(f.d, f.n, &s) == XERO_FILE_OK && near(s.sure, SURE[k].sure, 0.002);
    }
    check(ok, "what an average is sure to, as the ADR's table");
    for (int i = 0; i < 20; i++) {
        v[i] = 313000;
    }
    make_file(&f, AS_THE_XERO, WHEN, v, 20);
    ok = xero_session_read(f.d, f.n, &s) == XERO_FILE_OK && near(s.sure, 0.313, 1e-4) && s.sd == 0;
    make_file(&f, AS_THE_XERO, WHEN, v, 1);
    ok = ok && xero_session_read(f.d, f.n, &s) == XERO_FILE_OK && s.sure == 0 && s.shots == 1;
    check(ok, "never surer than the Xero itself, 0.1%; from one shot, not known");

    make_file(&f, AS_THE_XERO, WHEN, v, 0);
    check(state_of(&f) == XERO_FILE_EMPTY, "a session with no shot left in it is empty, not damaged");

    /* Damage: no byte changed or cut off gets through, and none is read past the end (built with the address sanitizer) */
    speeds_of(v, 20, 9);
    make_file(&f, AS_THE_XERO, WHEN, v, 20);
    ok = true;
    for (size_t i = 0; i < f.n; i++) {
        g = f;
        g.d[i] ^= 0x04;
        ok = ok && state_of(&g) == XERO_FILE_DAMAGED;
        uint8_t *cut = malloc(i + 1);
        memcpy(cut, f.d, i + 1);
        ok = ok && (i + 1 == f.n || xero_session_read(cut, i, &s) == XERO_FILE_DAMAGED);
        free(cut);
    }
    check(ok, "a file with any byte changed, or cut short anywhere, is damaged");
    srand(4);
    for (int k = 0; k < 200000; k++) {          /* sealed again after the damage, so the reader itself meets it */
        g = f;
        for (int i = 0; i < 1 + rand() % 4; i++) {
            g.d[rand() % (int)g.n] = (uint8_t)rand();
        }
        seal_file(&g);
        uint8_t *exact = malloc(g.n);
        memcpy(exact, g.d, g.n);
        xero_session_read(exact, g.n, &s);
        ok = ok && s.shots >= 0 && s.shots <= 1400;
        free(exact);
    }
    check(ok, "200000 files with nonsense in them and a good CRC: nothing read past their end");
}

/* ---- the protocol ------------------------------------------------------------------------------------------------------- */

static made_t s_made[MADE_MAX];
static xero_link_t s_x;
static xero_file_t s_list[XERO_FILES_MAX];

/* Every session of `p` read, in the list's order; how many were right. *r: how it ended */
static int read_all(pretend_t *p, xero_result_t *r, int *listed) {
    xero_port_t port;
    int right = 0;
    pretend_start(p, &port);
    *listed = 0;
    *r = xero_open(&s_x, &port);
    *r = *r == XERO_OK ? xero_list(&s_x, s_list, listed) : *r;
    for (int i = 0; i < *listed && *r != XERO_LOST && *r != XERO_SILENT; i++) {
        *r = xero_read(&s_x, &s_list[i]);
        for (int k = 0; k < p->n && *r == XERO_OK; k++) {
            if (s_x.in_file == p->files[k].n && memcmp(s_x.file, p->files[k].d, s_x.in_file) == 0) {
                right++;
                break;
            }
        }
    }
    xero_close(&s_x);
    return right;
}

static void talk(void) {
    static uint32_t v[1400];
    int listed = 0;
    xero_result_t r;
    for (int i = 0; i < MADE_MAX; i++) {
        const int n = i == 0 ? 1 : i == 1 ? 100 : i == 2 ? 1400 : 2 + i % 30;
        speeds_of(v, n, 100u + (unsigned)i);
        make_file(&s_made[i], AS_THE_XERO, WHEN + 3600 * i, v, n);
    }
    static const size_t PACKETS[] = {20, 64, 182, 244};
    bool ok = true;
    for (int k = 0; k < 4; k++) {
        pretend_t p = {.packet = PACKETS[k], .files = s_made, .n = 50};
        ok = ok && read_all(&p, &r, &listed) == 50 && r == XERO_OK && listed == 50 && p.closed == 1 && p.pulled == 50 && p.listed == 1;
        if (p.wrong[0]) {
            printf("     packets of %u: %s\n", (unsigned)PACKETS[k], p.wrong);
            ok = false;
        }
        for (int i = 1; i < listed; i++) {
            ok = ok && s_list[i - 1].most >> 32 > s_list[i].most >> 32;
        }
    }
    check(ok, "50 sessions listed, the newest first, and read to the byte, in packets of 20 to 244; nothing else asked for");

    pretend_t none = {.packet = 20, .files = s_made, .n = 0};
    check(read_all(&none, &r, &listed) == 0 && r == XERO_OK && listed == 0 && !none.wrong[0], "a Xero with no session");
    pretend_t full = {.packet = 20, .files = s_made, .n = MADE_MAX};
    check(read_all(&full, &r, &listed) == MADE_MAX && r == XERO_OK && !full.wrong[0], "a Xero with 100");
    pretend_t again = {.packet = 20, .files = s_made, .n = 8, .stutters = true};
    check(read_all(&again, &r, &listed) == 8 && r == XERO_OK && !again.wrong[0], "packets sent twice, or before their turn");
    pretend_t some = {.packet = 20, .files = s_made, .n = 8, .refuses = 3, .spoils = 5, .cuts = 7};
    check(read_all(&some, &r, &listed) == 5 && listed == 8 && !some.wrong[0],
          "one refused, one damaged and one cut short: the other five are read");

    /* Gone at any moment: it ends there, with what was read whole */
    int packets = 0;
    ok = true;
    for (int at = 1; at < 4000; at++) {
        pretend_t gone = {.packet = 20, .files = s_made, .n = 5, .drops_at = at};
        const int right = read_all(&gone, &r, &listed);
        ok = ok && !gone.wrong[0] && right <= 5 && (r == XERO_LOST || right == 5);
        packets += right < 5;
    }
    check(ok && packets > 500, "switched off after any of its packets: lost, and what was read whole stays");
    ok = true;
    for (int at = 1; at < 400; at += 7) {
        pretend_t still = {.packet = 20, .files = s_made, .n = 5, .silent_at = at};
        const int right = read_all(&still, &r, &listed);
        ok = ok && !still.wrong[0] && (r == XERO_SILENT || right == 5);
    }
    check(ok, "it stops answering: the station does not wait for ever");
}

/* ---- a file on this PC ----------------------------------------------------------------------------------------------------- */

static int show(int n, char **names) {
    static uint8_t d[1 << 20];
    static xero_session_t s;
    for (int i = 0; i < n; i++) {
        FILE *f = fopen(names[i], "rb");
        const size_t len = f ? fread(d, 1, sizeof d, f) : 0;
        if (f) {
            fclose(f);
        }
        if (xero_session_read(d, len, &s) != XERO_FILE_OK) {
            printf("none\n");
            continue;
        }
        printf("%lld %d %.4f %.4f %.4f %.4f %.4f\n", (long long)s.when, s.shots, s.average, s.sd, s.slowest, s.fastest, s.sure);
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc > 2 && strcmp(argv[1], "file") == 0) {
        return show(argc - 2, argv + 2);
    }
    files();
    talk();
    printf("%s\n", s_failed ? "FAILED" : "all right");
    return s_failed;
}
