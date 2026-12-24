/* Gesture detectors over IMU, radar trajectory, humidity and microphone level. Pure C. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* events returned as a bit mask */
#define G_TAP       (1u << 0)
#define G_SHAKE     (1u << 1)
#define G_FACEDOWN  (1u << 2)   /* became face down */
#define G_FACEUP    (1u << 3)
#define G_SWIPE_L   (1u << 4)
#define G_SWIPE_R   (1u << 5)
#define G_SWIPE_U   (1u << 6)
#define G_SWIPE_D   (1u << 7)
#define G_PUSH      (1u << 8)
#define G_PULL      (1u << 9)
#define G_CIRCLE_CW (1u << 10)
#define G_CIRCLE_CC (1u << 11)
#define G_CLAP      (1u << 12)
#define G_BREATH    (1u << 13)  /* breath started */

typedef struct {
    float    lp[3];            /* gravity estimate, g: gyro moves it at once, accelerometer corrects drift */
    uint32_t last_ms;
    bool     init, facedown;
    uint32_t fd_since, fu_since;
    uint32_t tap_block, shake_block;
    uint32_t spike_t;          /* pending tap candidate time, 0 = none */
    uint32_t rev_t[4];         /* last strong reversals */
    int      rev_sign, rev_axis;
    float    tilt_x, tilt_y;   /* degrees */
} imu_gest_t;

void     imu_gest_init(imu_gest_t *g);
uint32_t imu_gest_step(imu_gest_t *g, uint32_t ms, const float acc_g[3], const float gyr_dps[3]);

#define TRAJ_N 40
typedef struct {
    struct { uint32_t t; float x, y, r; } h[TRAJ_N];
    int      n, head;
    uint32_t block, last_t;
} traj_gest_t;

void     traj_gest_init(traj_gest_t *g);
/* call for every radar frame; present=false clears the history after a short gap */
uint32_t traj_gest_step(traj_gest_t *g, uint32_t ms, bool present, float x, float y, float range_m);

typedef struct { float base; bool init, active; uint32_t last; float strength; } breath_t;
uint32_t breath_step(breath_t *b, uint32_t ms, float rh);

typedef struct { float floor_db, prev_db; bool init; uint32_t block; } clap_t;
void     clap_init(clap_t *c);
uint32_t clap_step(clap_t *c, uint32_t ms, float level_db);
