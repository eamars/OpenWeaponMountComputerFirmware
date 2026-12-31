/* The GNSS module's satellite receiver and barometer (ADR-039) on a PC: the receiver's bytes made up here, good, bad and
 * broken, and the barometer against its datasheet's own example. compass_check.py runs it first */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gnss_barometer.h"
#include "gnss_receiver.h"

static int s_failed;

static void check(bool ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    s_failed += !ok;
}

static size_t message(uint8_t *out, uint8_t cls, uint8_t id, const uint8_t *says, size_t n) {
    const uint8_t head[6] = {0xb5, 0x62, cls, id, (uint8_t)n, (uint8_t)(n >> 8)};
    memcpy(out, head, 6);
    memcpy(out + 6, says, n);
    uint8_t a = 0, b = 0;
    for (size_t i = 2; i < 6 + n; i++) {
        a = (uint8_t)(a + out[i]);
        b = (uint8_t)(b + a);
    }
    out[6 + n] = a;
    out[7 + n] = b;
    return n + 8;
}

static void put(uint8_t *p, int32_t v) {
    memcpy(p, &v, 4);
}

/* A fix message: 2026-12-31 01:02:03, 45.01234 S 169.01234 E, 42 m up */
static size_t fix(uint8_t *out, int used, int error_mm) {
    uint8_t p[92] = {[4] = 2026 & 0xff, [5] = 2026 >> 8, [6] = 12, [7] = 31, [8] = 1, [9] = 2, [10] = 3, [11] = 7,
                     [20] = 3, [21] = 1};
    p[23] = (uint8_t)used;
    put(p + 24, 1690123400);
    put(p + 28, -450123400);
    put(p + 36, 42000);
    put(p + 40, error_mm);
    return message(out, 0x01, 0x07, p, sizeof p);
}

static void the_receiver(void) {
    static uint8_t in[4096], one[128];
    gnss_receiver_t g = {0};
    const char *text = "$GNRMC,,V,,,,,,,,,,N,V*37\r\n";
    uint8_t sats[8 + 12 * 22] = {[5] = 22};
    for (int i = 0; i < 20; i++) {
        sats[8 + 12 * i + 2] = (uint8_t)(20 + i);
    }
    size_t n = strlen(text);
    memcpy(in, text, n);
    n += fix(in + n, 14, 3900);
    n += message(in + n, 0x01, 0x35, sats, sizeof sats);
    int fixes = 0;
    for (size_t i = 0; i < n; i++) {
        fixes += gnss_receiver_take(&g, in + i, 1);
    }
    check(fixes == 1 && fabs(g.latitude_deg + 45.01234) < 1e-6 && fabs(g.longitude_deg - 169.01234) < 1e-6 &&
          fabs(g.height_m - 42) < 1e-6 && fabs(g.error_m - 3.9) < 1e-6, "a position, a byte at a time, after its text");
    check(g.seen == 20 && g.strongest[0] == 39 && g.used == 14, "the satellites");
    check(g.time_known && gnss_receiver_utc(&g) == 1798678923, "the time");
    check(gnss_receiver_good(&g), "a good one is gone by");

    n = fix(one, 5, 3000);
    gnss_receiver_take(&g, one, n);
    check(!gnss_receiver_good(&g), "five satellites, sure of itself: not gone by");
    n = fix(one, 9, 80000);
    gnss_receiver_take(&g, one, n);
    check(!gnss_receiver_good(&g), "80 m off: not gone by");
    n = fix(one, 9, 20000);
    gnss_receiver_take(&g, one, n);
    check(gnss_receiver_good(&g), "under a roof, 20 m: gone by");
    const uint8_t faked[16] = {[7] = 2 << 3};
    gnss_receiver_take(&g, in, message(in, 0x01, 0x03, faked, sizeof faked));
    check(!gnss_receiver_good(&g), "faked satellites: not gone by");

    const unsigned was = g.fixes;
    one[40] ^= 1;
    gnss_receiver_take(&g, one, n);
    one[40] ^= 1;
    check(g.bad == 1 && g.fixes == was, "a byte changed on the way: not taken");
    gnss_receiver_take(&g, one, 50);
    for (int i = 0; i < 3; i++) {
        gnss_receiver_take(&g, one, n);
    }
    check(g.fixes > was, "cut in the middle: found again");
    for (int i = 0; i < 200000; i++) {
        const uint8_t any = (uint8_t)rand();
        gnss_receiver_take(&g, &any, 1);
    }
    const unsigned noise = g.fixes;
    for (int i = 0; i < 16; i++) {
        gnss_receiver_take(&g, one, n);
    }
    check(g.fixes > noise, "after 200 KB of noise: found again");
}

/* A BMP280 with its datasheet's example in it (BST-BMP280-DS001, 3.12): 100653.27 Pa */
static bool chip_read(uint8_t reg, uint8_t *data, size_t n) {
    static const int CAL[12] = {27504, 26435, -1000, 36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000};
    static const int32_t P = 415148, T = 519888;
    uint8_t m[256] = {[0xD0] = 0x58};
    for (int i = 0; i < 12; i++) {
        m[0x88 + 2 * i] = (uint8_t)CAL[i];
        m[0x89 + 2 * i] = (uint8_t)(CAL[i] >> 8);
    }
    for (int i = 0; i < 2; i++) {
        const int32_t v = i ? T : P;
        m[0xF7 + 3 * i] = (uint8_t)(v >> 12);
        m[0xF8 + 3 * i] = (uint8_t)(v >> 4);
        m[0xF9 + 3 * i] = (uint8_t)(v << 4);
    }
    memcpy(data, m + reg, n);
    return true;
}

static bool chip_write(uint8_t reg, const uint8_t *data, size_t n) {
    (void)reg, (void)data, (void)n;
    return true;
}

int receiver_check(void) {
    the_receiver();
    static const gnss_module_bus_t BUS = {chip_read, chip_write, NULL};
    gnss_barometer_t b;
    double hpa = 0;
    const bool read = gnss_barometer_start(&b, &BUS) && gnss_barometer_read(&b, &BUS, &hpa);
    check(read && fabs(hpa - 1006.5327) < 0.001, "the barometer, its datasheet's example");
    return s_failed;
}
