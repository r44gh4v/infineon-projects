/* BMI270, DPS368 and SHT40 on the 1.8 V I2C bus (drivers carried over from e84-shell). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

extern uint32_t millis(void);

typedef struct { bool i2c, imu, dps, sht; uint32_t errors; } sensors_t;
extern sensors_t sensors;

void sensors_init(void);
bool i2c_reg_write(uint8_t addr, uint8_t reg, const uint8_t *d, uint16_t n);     /* same bus, other chips */
bool i2c_reg_read(uint8_t addr, uint8_t reg, uint8_t *d, uint16_t n);
bool imu_read(float acc_g[3], float gyr_dps[3]);
bool baro_read(float *pa);                 /* true when a fresh reading was taken */
bool sht_poll(float *temp_c, float *rh);   /* non-blocking; true when a new pair arrived */
