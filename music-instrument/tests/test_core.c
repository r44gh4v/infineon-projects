/* Host tests for the portable core. Build and run: python tests/run_tests.py */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gesture.h"
#include "radar_dsp.h"

static int fails = 0, checks = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define PI 3.14159265f

/* ---------------------------------------------------------------- radar */
typedef struct { float r, v, az, el, amp; } tgt_t;

static float noise(void) { return ((float)(rand() % 2001) - 1000.0f) / 1000.0f; }

/* Synthetic beat signal: static clutter at 0.9 m plus an optional moving target. */
static void synth(uint16_t *f, const tgt_t *t, float time_s)
{
    for (int c = 0; c < RD_NC; c++) {
        float tc = time_s + (float)c * RD_CHIRP_S;
        for (int n = 0; n < RD_NS; n++) {
            for (int rx = 0; rx < RD_NRX; rx++) {
                float s = 2048.0f + 3.0f * noise();
                s += 200.0f * cosf(2.0f * PI * (0.9f / RD_BIN_M) * (float)n / RD_NS + 0.7f * (float)rx);
                if (t) {
                    float r = t->r + t->v * tc;
                    float ph = 4.0f * PI * r / RD_LAMBDA_M;
                    /* RX3 is the reference: az = phase(RX3)-phase(RX1), el = phase(RX3)-phase(RX2) */
                    if (rx == 0) { ph -= PI * t->az; }
                    if (rx == 1) { ph -= PI * t->el; }
                    s += t->amp * cosf(2.0f * PI * (r / RD_BIN_M) * (float)n / RD_NS + ph);
                }
                if (s < 0) { s = 0; }
                if (s > 4095) { s = 4095; }
                f[(c * RD_NS + n) * RD_NRX + rx] = (uint16_t)s;
            }
        }
    }
}

static void test_radar(void)
{
    static uint16_t f[RD_FRAME];
    static radar_dsp_t d;
    radar_target_t o;
    radar_dsp_init(&d);
    for (int i = 0; i < 30; i++) { synth(f, NULL, (float)i * 0.03f); radar_dsp_process(&d, f, &o); }
    CHECK(!o.present, "static clutter only must not be a target (snr %.1f mag %.1f)", (double)o.snr, (double)o.mag);

    const tgt_t cases[] = {
        { 0.30f, 0.20f,  0.40f, -0.30f, 250.0f },
        { 0.50f, -0.35f, -0.55f, 0.25f, 150.0f },
        { 0.20f, 0.00f,  0.00f,  0.50f, 300.0f },   /* hand held still */
    };
    for (unsigned k = 0; k < sizeof cases / sizeof cases[0]; k++) {
        radar_dsp_init(&d);
        for (int i = 0; i < 20; i++) { synth(f, NULL, (float)i * 0.03f); radar_dsp_process(&d, f, &o); }
        for (int i = 0; i < 5; i++) { synth(f, &cases[k], 0.0f); radar_dsp_process(&d, f, &o); }
        CHECK(o.present, "case %u: target not found (snr %.1f mag %.1f)", k, (double)o.snr, (double)o.mag);
        CHECK(fabsf(o.range_m - cases[k].r) < 0.05f, "case %u: range %.3f want %.3f", k, (double)o.range_m, (double)cases[k].r);
        CHECK(fabsf(o.az - cases[k].az) < 0.12f, "case %u: az %.2f want %.2f", k, (double)o.az, (double)cases[k].az);
        CHECK(fabsf(o.el - cases[k].el) < 0.12f, "case %u: el %.2f want %.2f", k, (double)o.el, (double)cases[k].el);
    }
    /* target leaves: presence must drop */
    for (int i = 0; i < 10; i++) { synth(f, NULL, 0.0f); radar_dsp_process(&d, f, &o); }
    CHECK(!o.present, "target gone but still present (snr %.1f mag %.1f)", (double)o.snr, (double)o.mag);
}

/* ---------------------------------------------------------------- IMU: 200 Hz traces */
static uint32_t run_imu(imu_gest_t *g, uint32_t *ms, int n, float (*fx)(int), float z)
{
    uint32_t ev = 0;
    for (int i = 0; i < n; i++) {
        float a[3] = { fx ? fx(i) : 0.0f, 0.0f, z };
        a[0] += 0.01f * noise(); a[1] += 0.01f * noise(); a[2] += 0.01f * noise();
        ev |= imu_gest_step(g, *ms, a, (const float[3]){ 0 });
        *ms += 5;
    }
    return ev;
}
static float tap_x(int i)   { return (i >= 2 && i < 5) ? 1.3f : 0.0f; }
static float shake_x(int i) { return (i < 160) ? 1.8f * sinf(2.0f * PI * 5.0f * (float)i * 0.005f) : 0.0f; }
static float slow_x(int i)  { return 0.7f * sinf(2.0f * PI * 0.5f * (float)i * 0.005f); }

static void test_imu(void)
{
    imu_gest_t g;
    uint32_t ms = 1000, ev;
    imu_gest_init(&g);
    ev = run_imu(&g, &ms, 400, NULL, 1.0f);
    CHECK(ev == 0, "still board produced events 0x%x", ev);
    ev = run_imu(&g, &ms, 100, tap_x, 1.0f);
    CHECK(ev == G_TAP, "tap gave 0x%x", ev);
    run_imu(&g, &ms, 200, NULL, 1.0f);
    ev = run_imu(&g, &ms, 300, shake_x, 1.0f);
    CHECK((ev & G_SHAKE) && !(ev & G_TAP), "shake gave 0x%x", ev);
    run_imu(&g, &ms, 400, NULL, 1.0f);
    ev = run_imu(&g, &ms, 800, slow_x, 0.8f);
    CHECK(ev == 0, "slow tilting gave 0x%x", ev);
    ev = run_imu(&g, &ms, 300, NULL, -1.0f);
    CHECK(ev & G_FACEDOWN, "face down gave 0x%x", ev);
    ev = run_imu(&g, &ms, 300, NULL, 1.0f);
    CHECK(ev & G_FACEUP, "face up gave 0x%x", ev);
}

/* Quick 45 degree roll at 225 deg/s: with the gyro the angle must keep up, not trail behind. */
static void test_tilt_lag(void)
{
    for (int dir = -1; dir <= 1; dir += 2) {
        imu_gest_t g;
        imu_gest_init(&g);
        float worst = 0.0f;
        for (int i = 0; i < 140; i++) {
            float t = (float)(i - 100) / 40.0f, ang = (float)dir * 45.0f / 57.29578f * (t < 0 ? 0 : t > 1 ? 1 : t);
            float w = (i > 100) ? (float)dir * 225.0f : 0.0f;
            float a[3] = { sinf(ang), 0.0f, cosf(ang) }, gy[3] = { 0.0f, -w, 0.0f };     /* +y turn lowers x: da = a x w */
            imu_gest_step(&g, 1000u + 5u * (uint32_t)i, a, gy);
            float want = atan2f(a[0], fabsf(a[2]) + 0.15f) * 57.29578f, e = fabsf(g.tilt_x - want);
            if (e > worst) { worst = e; }
        }
        CHECK(worst < 1.5f, "tilt trails by %.1f degrees", (double)worst);
    }
}

/* ---------------------------------------------------------------- radar trajectories: 33 fps */
static uint32_t run_path(float x0, float y0, float r0, float x1, float y1, float r1, int n)
{
    traj_gest_t g;
    uint32_t ev = 0, ms = 1000;
    traj_gest_init(&g);
    for (int i = 0; i < 40; i++) {
        float t = i < n ? (float)i / (float)(n - 1) : 1.0f;
        ev |= traj_gest_step(&g, ms, true, x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, r0 + (r1 - r0) * t);
        ms += 30;
    }
    return ev;
}

static void test_traj(void)
{
    uint32_t ev;
    ev = run_path(-0.6f, 0.0f, 0.3f, 0.6f, 0.05f, 0.3f, 8);
    CHECK(ev == G_SWIPE_R, "swipe right gave 0x%x", ev);
    ev = run_path(0.6f, 0.0f, 0.3f, -0.6f, 0.0f, 0.3f, 8);
    CHECK(ev == G_SWIPE_L, "swipe left gave 0x%x", ev);
    ev = run_path(0.0f, -0.6f, 0.3f, 0.0f, 0.6f, 0.3f, 8);
    CHECK(ev == G_SWIPE_U, "swipe up gave 0x%x", ev);
    ev = run_path(0.0f, 0.0f, 0.5f, 0.0f, 0.0f, 0.2f, 9);
    CHECK(ev == G_PUSH, "push gave 0x%x", ev);
    ev = run_path(0.0f, 0.0f, 0.2f, 0.0f, 0.0f, 0.5f, 9);
    CHECK(ev == G_PULL, "pull gave 0x%x", ev);
    ev = run_path(0.1f, 0.1f, 0.3f, 0.12f, 0.1f, 0.31f, 20);
    CHECK(ev == 0, "still hand gave 0x%x", ev);

    for (int dir = -1; dir <= 1; dir += 2) {   /* circle: one revolution in ~0.9 s */
        traj_gest_t g;
        uint32_t ms = 1000, seen = 0;
        traj_gest_init(&g);
        for (int i = 0; i < 40; i++) {
            float a = (float)dir * 2.0f * PI * (float)i / 30.0f;
            seen |= traj_gest_step(&g, ms, true, 0.4f * cosf(a), 0.4f * sinf(a), 0.3f);
            ms += 30;
        }
        uint32_t want = dir > 0 ? G_CIRCLE_CC : G_CIRCLE_CW;
        CHECK(seen == want, "circle dir %d gave 0x%x", dir, seen);
    }
}

/* ---------------------------------------------------------------- breath and clap */
static void test_breath_clap(void)
{
    breath_t b = { 0 };
    uint32_t ms = 1000, ev = 0;
    for (int i = 0; i < 40; i++) { ev |= breath_step(&b, ms, 45.0f + 0.1f * noise()); ms += 250; }
    CHECK(ev == 0, "steady humidity gave 0x%x", ev);
    for (int i = 0; i < 12; i++) { ev |= breath_step(&b, ms, 45.0f + 1.5f * (float)i); ms += 250; }
    CHECK(ev == G_BREATH && b.strength > 0.3f, "breath gave 0x%x strength %.2f", ev, (double)b.strength);

    clap_t c;
    clap_init(&c);
    ev = 0; ms = 1000;
    for (int i = 0; i < 100; i++) { ev |= clap_step(&c, ms, -55.0f + noise()); ms += 16; }
    CHECK(ev == 0, "quiet room gave 0x%x", ev);
    CHECK(clap_step(&c, ms, -12.0f) == G_CLAP, "clap not detected");
    ms += 16;
    ev = 0;
    for (int i = 0; i < 100; i++) { ev |= clap_step(&c, ms, -25.0f + noise()); ms += 16; }
    CHECK(ev == 0, "sustained loud sound gave claps 0x%x", ev);
}

int main(void)
{
    srand(1);
    test_radar();
    test_imu();
    test_tilt_lag();
    test_traj();
    test_breath_clap();
    printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
