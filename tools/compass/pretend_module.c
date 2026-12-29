#include "pretend_module.h"

#include <math.h>
#include <string.h>

/* The BMI270's registers used (its datasheet's names) */
enum { CHIP_ID = 0x00, STATUS = 0x03, DATA_0 = 0x04, DATA_8 = 0x0C, INTERNAL_STATUS = 0x21, AUX_DEV_ID = 0x4B,
       AUX_IF_CONF = 0x4C, AUX_RD_ADDR = 0x4D, AUX_WR_ADDR = 0x4E, AUX_WR_DATA = 0x4F, INIT_CTRL = 0x59, INIT_ADDR_0 = 0x5B,
       INIT_DATA = 0x5E, IF_CONF = 0x6B, PWR_CONF = 0x7C, PWR_CTRL = 0x7D, CMD = 0x7E };
/* The BMM150's */
enum { M_CHIP_ID = 0x40, M_DATA = 0x42, M_POWER = 0x4B, M_OP_MODE = 0x4C };

static pretend_t s_what;
static uint8_t s_reg[128], s_mag[128];
static int s_uploaded, s_left = -1;
static bool s_quiet;
static float s_acc[3], s_gyro[3], s_field[3];
static unsigned s_time;
long pretend_waited_us;
int pretend_transfers;

static void put16(uint8_t *at, int v) {
    at[0] = (uint8_t)(v & 0xFF);
    at[1] = (uint8_t)((v >> 8) & 0xFF);
}

static void bmi_reset(void) {
    memset(s_reg, 0, sizeof s_reg);
    s_reg[CHIP_ID] = s_what == PRETEND_OTHER ? 0x31 : 0x24;
    s_reg[PWR_CONF] = 0x03;                     /* advanced power save on, as after a reset */
    s_uploaded = 0;
}

/* The BMM150's trim: with these and rhall as xyz1, its compensation is x = (raw * (x2 + 160) / 32 + x1 * 8) / 16, and
 * z = raw * 2048 / (z2 + z1 * xyz1 / 32768) */
#define XYZ1 6500
static void bmm_reset(void) {
    memset(s_mag, 0, sizeof s_mag);
    put16(&s_mag[0x68], 640);                   /* z2 */
    put16(&s_mag[0x6A], 22000);                 /* z1 */
    put16(&s_mag[0x6C], XYZ1);
    s_mag[0x64] = 26;                           /* x2 */
    s_mag[0x65] = 26;                           /* y2 */
    s_mag[0x71] = 29;                           /* xy1 */
}

/* Its data registers from the field: asleep, or without power, they do not change */
static void measure(void) {
    if (s_what != PRETEND_FITTED || s_quiet || !(s_mag[M_POWER] & 1) || (s_mag[M_OP_MODE] >> 1 & 3) != 0) {
        return;
    }
    /* the station's frame to the chip's: gnss_module.c's tables, the other way */
    const float chip[3] = {-s_field[0], s_field[1], -s_field[2]};
    s_time++;
    for (int i = 0; i < 2; i++) {
        const float raw = chip[i] * 16 * 32 / 186 + (float)(s_time % 3) * 0.4f;     /* its last bit is never quiet */
        put16(&s_mag[M_DATA + 2 * i], (int)lroundf(raw) * 8);
    }
    const float per = 640 + 22000.0f * XYZ1 / 32768;
    put16(&s_mag[M_DATA + 4], (int)lroundf(chip[2] * per / 2048) * 2);
    put16(&s_mag[M_DATA + 6], XYZ1 * 4 | 1);
}

static bool aux_answers(void) {
    return s_what == PRETEND_FITTED && (s_reg[AUX_DEV_ID] >> 1) == 0x10 && (s_reg[IF_CONF] & 0x20) != 0 &&
           (s_reg[PWR_CTRL] & 0x01) != 0 && (s_reg[0x68] & 3) != 0;
}

static void aux_fetch(uint8_t from, int n) {
    measure();
    for (int i = 0; i < n; i++) {
        const uint8_t r = (uint8_t)(from + i);
        /* suspended, only its power register answers */
        s_reg[DATA_0 + i] = !aux_answers() ? 0 : r == M_CHIP_ID ? (s_mag[M_POWER] & 1 ? 0x32 : 0) : s_mag[r & 127];
    }
}

static bool goes(void) {
    pretend_transfers++;
    if (s_what == PRETEND_NONE || s_left == 0) {
        return false;
    }
    s_left -= s_left > 0;
    return true;
}

static bool read(uint8_t reg, uint8_t *data, size_t n) {
    if (!goes()) {
        return false;
    }
    if (reg <= DATA_0 && reg + n > DATA_8 && s_reg[INTERNAL_STATUS] == 1) {        /* a whole reading */
        const float *const v[2] = {s_acc, s_gyro};
        const float full[2] = {2, 250};
        for (int k = 0; k < 2; k++) {
            const float chip[3] = {-v[k][0], v[k][1], -v[k][2]};
            for (int i = 0; i < 3 && (s_reg[PWR_CTRL] & (k ? 0x02 : 0x04)); i++) {
                put16(&s_reg[DATA_8 + 6 * k + 2 * i], (int)lroundf(chip[i] * 32768 / full[k]));
            }
        }
        if (!(s_reg[AUX_IF_CONF] & 0x80)) {     /* the field, which it reads by itself */
            aux_fetch(s_reg[AUX_RD_ADDR], 8);
        }
    }
    memcpy(data, &s_reg[reg], n);
    return true;
}

static bool write(uint8_t reg, const uint8_t *data, size_t n) {
    if (!goes()) {
        return false;
    }
    if (reg == INIT_DATA) {                     /* its 8 KB, in order, while its loading is off */
        const int at = (s_reg[INIT_ADDR_0] & 0x0F) * 2 + s_reg[INIT_ADDR_0 + 1] * 32;
        s_uploaded = at == s_uploaded && s_reg[INIT_CTRL] == 0 ? s_uploaded + (int)n : -1;
        return true;
    }
    for (size_t i = 0; i < n; i++) {
        s_reg[(reg + i) & 127] = data[i];
        switch (reg + i) {
        case CMD:
            if (data[i] == 0xB6) {
                bmi_reset();
            }
            break;
        case INIT_CTRL:
            s_reg[INTERNAL_STATUS] = data[i] == 1 ? (s_uploaded == 8192 ? 1 : 2) : 0;
            break;
        case AUX_RD_ADDR:
            if (s_reg[AUX_IF_CONF] & 0x80) {
                aux_fetch(data[i], 8);
            }
            break;
        case AUX_WR_ADDR:                       /* writing the address sends the byte put before it */
            if (aux_answers() && ((s_mag[M_POWER] & 1) || data[i] == M_POWER)) {
                s_mag[data[i] & 127] = s_reg[AUX_WR_DATA];
                if (data[i] == M_POWER && (s_reg[AUX_WR_DATA] & 1)) {
                    s_mag[M_OP_MODE] = 0x06;    /* powered up, it sleeps until told otherwise */
                }
            }
            break;
        default:
            break;
        }
    }
    return true;
}

static void wait_us(uint32_t us) {
    pretend_waited_us += (long)us;
}

const gnss_module_bus_t pretend_bus = {read, write, wait_us};

void pretend_module(pretend_t what) {
    s_what = what;
    s_left = -1;
    s_quiet = false;
    bmi_reset();
    bmm_reset();
}

void pretend_held(const float acc[3], const float gyro[3], const float mag[3]) {
    memcpy(s_acc, acc, sizeof s_acc);
    memcpy(s_gyro, gyro, sizeof s_gyro);
    memcpy(s_field, mag, sizeof s_field);
}

void pretend_stops_after(int transfers) {
    s_left = transfers;
}

void pretend_compass_stops(bool stopped) {
    s_quiet = stopped;
}
