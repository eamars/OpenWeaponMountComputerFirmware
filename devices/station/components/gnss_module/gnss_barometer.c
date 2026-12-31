#include "gnss_barometer.h"

#define ID 0xD0
#define BMP280 0x58
#define CALIBRATION 0x88                    /* 12 words, the lower byte first */
#define CONTROL 0xF4
#define CONFIG 0xF5
#define DATA 0xF7                           /* pressure, then temperature: 20 bits each */
#define NOTHING 0x80000                     /* what they hold before the first reading */

static double word(const uint8_t *p, bool is_signed) {
    const uint16_t v = (uint16_t)(p[0] | p[1] << 8);
    return is_signed ? (double)(int16_t)v : (double)v;
}

bool gnss_barometer_start(gnss_barometer_t *b, const gnss_module_bus_t *bus) {
    uint8_t id = 0, c[24];
    if (!bus->read(ID, &id, 1) || id != BMP280 || !bus->read(CALIBRATION, c, sizeof c)) {
        return false;
    }
    for (int i = 0; i < 12; i++) {
        *(i < 3 ? &b->t[i] : &b->p[i - 3]) = word(c + 2 * i, i != 0 && i != 3);
    }
    const uint8_t config = 4 << 5 | 2 << 2;             /* a reading every half second, each smoothed over the last few */
    const uint8_t control = 2 << 5 | 5 << 2 | 3;        /* temperature twice, pressure 16 times, and on by itself */
    return bus->write(CONFIG, &config, 1) && bus->write(CONTROL, &control, 1);
}

double gnss_barometer_hpa(const gnss_barometer_t *b, int32_t raw_t, int32_t raw_p) {
    const double a = (raw_t / 16384.0 - b->t[0] / 1024) * b->t[1];
    const double c = raw_t / 131072.0 - b->t[0] / 8192;
    const double fine = a + c * c * b->t[2];
    double x = fine / 2 - 64000;
    double y = x * x * b->p[5] / 32768;
    y = (y + x * b->p[4] * 2) / 4 + b->p[3] * 65536;
    x = (b->p[2] * x * x / 524288 + b->p[1] * x) / 524288;
    x = (1 + x / 32768) * b->p[0];
    if (x <= 0) {
        return 0;
    }
    double pa = (1048576.0 - raw_p - y / 4096) * 6250 / x;
    pa += (b->p[8] * pa * pa / 2147483648.0 + pa * b->p[7] / 32768 + b->p[6]) / 16;
    return pa / 100;
}

bool gnss_barometer_read(const gnss_barometer_t *b, const gnss_module_bus_t *bus, double *hpa) {
    uint8_t d[6];
    if (!bus->read(DATA, d, sizeof d)) {
        return false;
    }
    const int32_t p = d[0] << 12 | d[1] << 4 | d[2] >> 4, t = d[3] << 12 | d[4] << 4 | d[5] >> 4;
    if (p == NOTHING || t == NOTHING) {
        return false;
    }
    *hpa = gnss_barometer_hpa(b, t, p);
    return *hpa >= 300 && *hpa <= 1100;                 /* what it can measure */
}
