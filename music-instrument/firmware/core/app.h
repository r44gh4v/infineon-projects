/* TESSERA: scenes, music logic and drawing. Pure C; the board (or the host simulator) feeds app_in_t,
 * and everything audible leaves as one-line JSON messages through plat_send(). */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "radar_dsp.h"

#define APP_W 320
#define APP_H 240
#define APP_BANDS 16

#define APP_VERSION "1.0"

typedef struct {
    uint32_t ms;
    bool  imu_new;    float acc[3], gyr[3];  /* g, degrees per second */
    bool  heading_ok; float heading;         /* degrees */
    bool  alt_ok;     float alt_m;
    bool  env_new;    float temp_c, rh;
    bool  radar_new;  radar_target_t radar;
    const float *radar_motion;               /* RD_NB values or NULL */
    bool  mic_new;    float mic_db; float band[APP_BANDS];   /* bands 0..1 */
    bool  btn;
} app_in_t;

void app_init(uint32_t ms);
void app_step(const app_in_t *in);
void app_render(uint16_t *fb, uint32_t ms);          /* APP_W x APP_H, native RGB565 */
bool app_command(int argc, char **argv);             /* false = unknown command */
void app_status(void);                               /* send the "st" message */
void app_leds(bool rgb[3], bool *led1, bool *led2);
void app_sample_ready(bool ok);                      /* the board finished a mic recording */

/* provided by the platform */
void plat_send(const char *line);                    /* one JSON line, no newline */
void plat_record(void);                              /* record a mic sample and stream it to the host */
