#include "sensors.h"
#include "cybsp.h"
#include "mtb_hal_i2c.h"
#include "bmi270.h"
#include <string.h>

#define I2C_TIMEOUT_MS  (10U)
#define ADDR_SHT40      (0x44U)
#define ADDR_DPS368     (0x77U)
#define ADDR_BMI270     (0x68U)

sensors_t sensors;

static mtb_hal_i2c_t            i2c;
static cy_stc_scb_i2c_context_t i2c_ctx;

static bool i2c_write(uint8_t addr, const uint8_t *d, uint16_t n, bool stop)
{
    return CY_RSLT_SUCCESS == mtb_hal_i2c_controller_write(&i2c, addr, d, n, I2C_TIMEOUT_MS, stop);
}
static bool i2c_read(uint8_t addr, uint8_t *d, uint16_t n)
{
    return CY_RSLT_SUCCESS == mtb_hal_i2c_controller_read(&i2c, addr, d, n, I2C_TIMEOUT_MS, true);
}
static bool reg_read(uint8_t addr, uint8_t reg, uint8_t *d, uint16_t n)
{
    if (!i2c_write(addr, &reg, 1, false)) {
        (void)Cy_SCB_I2C_MasterSendStop(CYBSP_I2C_CONTROLLER_HW, I2C_TIMEOUT_MS, &i2c_ctx);
        sensors.errors++;
        return false;
    }
    if (i2c_read(addr, d, n)) { return true; }
    sensors.errors++;
    return false;
}
static bool reg_write(uint8_t addr, uint8_t reg, const uint8_t *d, uint16_t n)
{
    static uint8_t buf[260];
    if (n > sizeof(buf) - 1) { return false; }
    buf[0] = reg;
    memcpy(&buf[1], d, n);
    return i2c_write(addr, buf, (uint16_t)(n + 1), true);
}
bool i2c_reg_write(uint8_t addr, uint8_t reg, const uint8_t *d, uint16_t n) { return sensors.i2c && reg_write(addr, reg, d, n); }
bool i2c_reg_read(uint8_t addr, uint8_t reg, uint8_t *d, uint16_t n) { return sensors.i2c && reg_read(addr, reg, d, n); }
static int32_t sext(uint32_t v, int bits) { return (v & (1u << (bits - 1))) ? (int32_t)(v - (1u << bits)) : (int32_t)v; }

/* ---------------------------------------------------------------- BMI270 (200 Hz, +-4 g) */
static struct bmi2_dev bmi;
static uint8_t bmi_addr = ADDR_BMI270;

static int8_t bmi_rd(uint8_t reg, uint8_t *d, uint32_t n, void *p)       { (void)p; return reg_read(bmi_addr, reg, d, (uint16_t)n) ? 0 : -1; }
static int8_t bmi_wr(uint8_t reg, const uint8_t *d, uint32_t n, void *p) { (void)p; return reg_write(bmi_addr, reg, d, (uint16_t)n) ? 0 : -1; }
static void bmi_delay(uint32_t us, void *p)
{
    (void)p;
    if (us >= 1000u) { Cy_SysLib_Delay(us / 1000u); us %= 1000u; }
    if (us) { Cy_SysLib_DelayUs((uint16_t)us); }
}

static bool bmi270_setup(void)
{
    bmi.intf = BMI2_I2C_INTF;
    bmi.read = bmi_rd;
    bmi.write = bmi_wr;
    bmi.delay_us = bmi_delay;
    bmi.intf_ptr = &bmi_addr;
    bmi.read_write_len = 128;
    if (BMI2_OK != bmi270_init(&bmi)) { return false; }

    struct bmi2_sens_config cfg[2];
    cfg[0].type = BMI2_ACCEL;
    cfg[1].type = BMI2_GYRO;
    if (BMI2_OK != bmi2_get_sensor_config(cfg, 2, &bmi)) { return false; }
    cfg[0].cfg.acc.odr = BMI2_ACC_ODR_200HZ;
    cfg[0].cfg.acc.range = BMI2_ACC_RANGE_4G;
    cfg[0].cfg.acc.bwp = BMI2_ACC_NORMAL_AVG4;
    cfg[0].cfg.acc.filter_perf = BMI2_PERF_OPT_MODE;
    cfg[1].cfg.gyr.odr = BMI2_GYR_ODR_200HZ;
    cfg[1].cfg.gyr.range = BMI2_GYR_RANGE_2000;
    cfg[1].cfg.gyr.bwp = BMI2_GYR_NORMAL_MODE;
    cfg[1].cfg.gyr.noise_perf = BMI2_POWER_OPT_MODE;
    cfg[1].cfg.gyr.filter_perf = BMI2_PERF_OPT_MODE;
    if (BMI2_OK != bmi2_set_sensor_config(cfg, 2, &bmi)) { return false; }
    uint8_t list[2] = { BMI2_ACCEL, BMI2_GYRO };
    return BMI2_OK == bmi2_sensor_enable(list, 2, &bmi);
}

bool imu_read(float a[3], float g[3])
{
    uint8_t d[12];
    if (!sensors.imu || !reg_read(bmi_addr, BMI2_ACC_X_LSB_ADDR, d, 12)) { return false; }
    for (int i = 0; i < 3; i++) {
        a[i] = (float)(int16_t)(d[2 * i] | (d[2 * i + 1] << 8)) * 4.0f / 32768.0f;
        g[i] = (float)(int16_t)(d[6 + 2 * i] | (d[7 + 2 * i] << 8)) * 2000.0f / 32768.0f;
    }
    return true;
}

/* ---------------------------------------------------------------- DPS368: pressure 32/s, 8x oversampling */
static struct { int32_t c0, c1, c00, c10, c01, c11, c20, c21, c30; } dps;

static bool dps368_init(void)
{
    uint8_t v = 0, c[18];
    uint32_t t0 = millis();
    do {
        if (!reg_read(ADDR_DPS368, 0x08, &v, 1)) { return false; }
    } while (((v & 0xC0) != 0xC0) && (millis() - t0 < 100));
    if (!reg_read(ADDR_DPS368, 0x10, c, 18)) { return false; }
    dps.c0  = sext(((uint32_t)c[0] << 4) | (c[1] >> 4), 12);
    dps.c1  = sext(((uint32_t)(c[1] & 0x0F) << 8) | c[2], 12);
    dps.c00 = sext(((uint32_t)c[3] << 12) | ((uint32_t)c[4] << 4) | (c[5] >> 4), 20);
    dps.c10 = sext(((uint32_t)(c[5] & 0x0F) << 16) | ((uint32_t)c[6] << 8) | c[7], 20);
    dps.c01 = sext(((uint32_t)c[8] << 8) | c[9], 16);
    dps.c11 = sext(((uint32_t)c[10] << 8) | c[11], 16);
    dps.c20 = sext(((uint32_t)c[12] << 8) | c[13], 16);
    dps.c21 = sext(((uint32_t)c[14] << 8) | c[15], 16);
    dps.c30 = sext(((uint32_t)c[16] << 8) | c[17], 16);
    uint8_t src = 0;
    if (!reg_read(ADDR_DPS368, 0x28, &src, 1)) { return false; }
    uint8_t prs_cfg = 0x53;                              /* 32 meas/s, 8x */
    uint8_t tmp_cfg = (uint8_t)((src & 0x80) | 0x20);    /* 4 meas/s, 1x */
    uint8_t cfg = 0x00, meas = 0x07;                     /* continuous P + T */
    return reg_write(ADDR_DPS368, 0x06, &prs_cfg, 1) && reg_write(ADDR_DPS368, 0x07, &tmp_cfg, 1) &&
           reg_write(ADDR_DPS368, 0x09, &cfg, 1)     && reg_write(ADDR_DPS368, 0x08, &meas, 1);
}

bool baro_read(float *pa)
{
    uint8_t st = 0, d[6];
    if (!sensors.dps || !reg_read(ADDR_DPS368, 0x08, &st, 1) || !(st & 0x10)) { return false; }  /* PRS_RDY */
    if (!reg_read(ADDR_DPS368, 0x00, d, 6)) { return false; }
    float praw = (float)sext(((uint32_t)d[0] << 16) | ((uint32_t)d[1] << 8) | d[2], 24) / 7864320.0f;
    float traw = (float)sext(((uint32_t)d[3] << 16) | ((uint32_t)d[4] << 8) | d[5], 24) / 524288.0f;
    *pa = (float)dps.c00 + praw * ((float)dps.c10 + praw * ((float)dps.c20 + praw * (float)dps.c30))
        + traw * (float)dps.c01 + traw * praw * ((float)dps.c11 + praw * (float)dps.c21);
    return true;
}

/* ---------------------------------------------------------------- SHT40: trigger, collect >= 10 ms later */
bool sht_poll(float *temp_c, float *rh)
{
    static bool pending;
    static uint32_t t0;
    if (!sensors.sht) { return false; }
    if (!pending) {
        uint8_t cmd = 0xFD;
        if (millis() - t0 >= 250u && i2c_write(ADDR_SHT40, &cmd, 1, true)) { pending = true; t0 = millis(); }
        return false;
    }
    if (millis() - t0 < 10u) { return false; }
    pending = false;
    uint8_t d[6];
    if (!i2c_read(ADDR_SHT40, d, 6)) { sensors.errors++; return false; }
    *temp_c = -45.0f + 175.0f * (float)((d[0] << 8) | d[1]) / 65535.0f;
    float h = -6.0f + 125.0f * (float)((d[3] << 8) | d[4]) / 65535.0f;
    *rh = h < 0 ? 0 : (h > 100 ? 100 : h);
    return true;
}

void sensors_init(void)
{
    if (CY_SCB_I2C_SUCCESS != Cy_SCB_I2C_Init(CYBSP_I2C_CONTROLLER_HW, &CYBSP_I2C_CONTROLLER_config, &i2c_ctx)) { return; }
    Cy_SCB_I2C_Enable(CYBSP_I2C_CONTROLLER_HW);
    sensors.i2c = (CY_RSLT_SUCCESS == mtb_hal_i2c_setup(&i2c, &CYBSP_I2C_CONTROLLER_hal_config, &i2c_ctx, NULL));
    if (!sensors.i2c) { return; }
    sensors.imu = bmi270_setup();
    sensors.dps = dps368_init();
    uint8_t cmd = 0x89;                     /* read serial number: proves the SHT40 answers */
    sensors.sht = i2c_write(ADDR_SHT40, &cmd, 1, true);
    Cy_SysLib_Delay(2);
}
