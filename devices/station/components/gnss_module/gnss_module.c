#include "gnss_module.h"

#include <string.h>

#include "bmi270.h"
#include "bmm150.h"

#define ACC_G 2                             /* the ranges, as the Tab5's own BMI270 runs */
#define GYRO_DPS 250
#define FULL 32768.0f

static const gnss_module_bus_t *s_bus;
static bool s_missed;                       /* a transfer was not answered since this was last cleared */
static struct bmi2_dev s_bmi;
static struct bmm150_dev s_bmm;
static uint8_t s_last[BMI2_AUX_NUM_BYTES];

/* The chips' axes as the station's: each of the station's, which of the chip's it is and which way. The BMI270's from a
 * published run on a Tab5 with the module (Sudrien's example, flat: its own BMI270 -0.019 -0.135 -0.974 g, the module's
 * +0.141 -0.016 -1.024 g, so a quarter turn between them); the BMM150's is taken to be the same. Neither has met a
 * module here: steps 3 and 4 of ADR-038's commissioning.md check them. tools/compass/pretend_module.c has them too */
typedef struct {
    int axis, sign;
} axis_t;
static const axis_t BMI270_AXES[3] = {{0, -1}, {1, 1}, {2, -1}};
static const axis_t BMM150_AXES[3] = {{0, -1}, {1, 1}, {2, -1}};

static void turned(const axis_t axes[3], const float chip[3], float station[3]) {
    for (int i = 0; i < 3; i++) {
        station[i] = (float)axes[i].sign * chip[axes[i].axis];
    }
}

/* ---- Bosch's calls to the bus ----------------------------------------------------------------------------------- */

/* A transfer not answered is kept in s_missed and read as zeros: told of it, Bosch's read of the BMM150 (read_aux_data)
 * would try for ever */
static int8_t bmi_read(uint8_t reg, uint8_t *data, uint32_t n, void *ptr) {
    (void)ptr;
    if (!s_bus->read(reg, data, n)) {
        s_missed = true;
        memset(data, 0, n);
    }
    return BMI2_INTF_RET_SUCCESS;
}

static int8_t bmi_write(uint8_t reg, const uint8_t *data, uint32_t n, void *ptr) {
    (void)ptr;
    s_missed |= !s_bus->write(reg, data, n);
    return BMI2_INTF_RET_SUCCESS;
}

static void wait_us(uint32_t us, void *ptr) {
    (void)ptr;
    s_bus->wait_us(us);
}

/* The BMM150's, through the BMI270 */
static int8_t bmm_read(uint8_t reg, uint8_t *data, uint32_t n, void *ptr) {
    (void)ptr;
    return bmi2_read_aux_man_mode(reg, data, (uint16_t)n, &s_bmi);
}

static int8_t bmm_write(uint8_t reg, const uint8_t *data, uint32_t n, void *ptr) {
    (void)ptr;
    return bmi2_write_aux_man_mode(reg, data, (uint16_t)n, &s_bmi);
}

/* ---- starting and reading ---------------------------------------------------------------------------------------- */

static bool start_bmi270(void) {
    s_bmi = (struct bmi2_dev){.intf = BMI2_I2C_INTF, .read = bmi_read, .write = bmi_write, .delay_us = wait_us,
                              .read_write_len = 64};
    if (bmi270_init(&s_bmi) != BMI2_OK) {
        return false;
    }
    struct bmi2_sens_config c[2] = {{.type = BMI2_ACCEL}, {.type = BMI2_GYRO}};
    if (bmi2_get_sensor_config(c, 2, &s_bmi) != BMI2_OK) {
        return false;
    }
    c[0].cfg.acc.odr = BMI2_ACC_ODR_100HZ;
    c[0].cfg.acc.range = BMI2_ACC_RANGE_2G;
    c[0].cfg.acc.bwp = BMI2_ACC_NORMAL_AVG4;
    c[0].cfg.acc.filter_perf = BMI2_PERF_OPT_MODE;
    c[1].cfg.gyr.odr = BMI2_GYR_ODR_100HZ;
    c[1].cfg.gyr.range = BMI2_GYR_RANGE_250;
    c[1].cfg.gyr.bwp = BMI2_GYR_NORMAL_MODE;
    c[1].cfg.gyr.filter_perf = BMI2_PERF_OPT_MODE;
    c[1].cfg.gyr.noise_perf = BMI2_PERF_OPT_MODE;
    return bmi2_set_sensor_config(c, 2, &s_bmi) == BMI2_OK;
}

/* The BMM150 set up register by register through the BMI270, which then reads it by itself with every reading of its own */
static bool start_bmm150(void) {
    const uint8_t pull_up = BMI2_ASDA_PUPSEL_2K;            /* the module has no resistors on that bus */
    struct bmi2_sens_config c = {.type = BMI2_AUX, .cfg.aux = {
        .aux_en = BMI2_ENABLE, .manual_en = BMI2_ENABLE, .fcu_write_en = BMI2_ENABLE,
        .man_rd_burst = BMI2_AUX_READ_LEN_3, .aux_rd_burst = BMI2_AUX_READ_LEN_3, .odr = BMI2_AUX_ODR_25HZ,
        .i2c_device_addr = BMM150_DEFAULT_I2C_ADDRESS, .read_addr = BMM150_REG_DATA_X_LSB}};
    const uint8_t all[3] = {BMI2_ACCEL, BMI2_GYRO, BMI2_AUX};
    if (bmi2_set_regs(BMI2_AUX_IF_TRIM, &pull_up, 1, &s_bmi) != BMI2_OK ||
        bmi2_set_sensor_config(&c, 1, &s_bmi) != BMI2_OK || bmi2_sensor_enable(all, 3, &s_bmi) != BMI2_OK) {
        return false;
    }
    /* bmm150_init says all is well whoever answers, or nobody: its chip's number says whether it did. It does nothing
     * with no intf_ptr */
    s_bmm = (struct bmm150_dev){.intf = BMM150_I2C_INTF, .intf_ptr = &s_bmi, .read = bmm_read, .write = bmm_write,
                                .delay_us = wait_us};
    struct bmm150_settings set = {.pwr_mode = BMM150_POWERMODE_NORMAL, .preset_mode = BMM150_PRESETMODE_HIGHACCURACY};
    uint8_t mode = 0xFF;
    if (bmm150_init(&s_bmm) != BMM150_OK || s_bmm.chip_id != BMM150_CHIP_ID ||
        bmm150_set_op_mode(&set, &s_bmm) != BMM150_OK || bmm150_set_presetmode(&set, &s_bmm) != BMM150_OK ||
        bmm150_get_op_mode(&mode, &s_bmm) != BMM150_OK || mode != BMM150_POWERMODE_NORMAL) {
        return false;
    }
    c.cfg.aux.manual_en = BMI2_DISABLE;
    return bmi2_set_sensor_config(&c, 1, &s_bmi) == BMI2_OK;
}

gnss_module_state_t gnss_module_start(const gnss_module_bus_t *bus) {
    s_bus = bus;
    memset(s_last, 0, sizeof s_last);
    s_missed = false;
    const bool bmi = start_bmi270(), bmm = bmi && start_bmm150();
    return !bmi || s_missed ? GNSS_MODULE_OTHER : bmm ? GNSS_MODULE_OK : GNSS_MODULE_NO_COMPASS;
}

bool gnss_module_read(float acc[3], float gyro[3], float mag[3], bool *mag_new) {
    struct bmi2_sens_data d;
    s_missed = false;
    if (bmi2_get_sensor_data(&d, &s_bmi) != BMI2_OK || s_missed) {
        return false;
    }
    const float a[3] = {(float)d.acc.x * ACC_G / FULL, (float)d.acc.y * ACC_G / FULL, (float)d.acc.z * ACC_G / FULL};
    const float g[3] = {(float)d.gyr.x * GYRO_DPS / FULL, (float)d.gyr.y * GYRO_DPS / FULL,
                        (float)d.gyr.z * GYRO_DPS / FULL};
    turned(BMI270_AXES, a, acc);
    turned(BMI270_AXES, g, gyro);
    *mag_new = memcmp(d.aux_data, s_last, sizeof s_last) != 0;
    memcpy(s_last, d.aux_data, sizeof s_last);
    struct bmm150_mag_data m;
    if (bmm150_aux_mag_data(d.aux_data, &m, &s_bmm) != BMM150_OK || (m.x == 0 && m.y == 0 && m.z == 0)) {
        *mag_new = false;                                   /* past its range, or not measured yet */
    } else {
        turned(BMM150_AXES, (const float[3]){m.x, m.y, m.z}, mag);
    }
    return true;
}
