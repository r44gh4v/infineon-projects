/* Host simulator: scripted sensor input -> screenshots (PPM) and the message stream. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"

static FILE *msgs;
void plat_send(const char *l) { fprintf(msgs, "%s\n", l); }
void plat_record(void) { app_sample_ready(true); }

static uint16_t fb[APP_W * APP_H];

static void shot(const char *name)
{
    char p[260];
    snprintf(p, sizeof p, "tests/build/%s.ppm", name);
    FILE *f = fopen(p, "wb");
    fprintf(f, "P6\n%d %d\n255\n", APP_W, APP_H);
    for (int i = 0; i < APP_W * APP_H; i++) {
        unsigned char rgb[3] = { (unsigned char)((fb[i] >> 8) & 0xF8), (unsigned char)((fb[i] >> 3) & 0xFC), (unsigned char)(fb[i] << 3) };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

static uint32_t ms = 0;
static void run(int millis, float tiltx, bool hand)
{
    for (int i = 0; i < millis; i += 5) {
        app_in_t in = { 0 };
        in.ms = ms;
        in.imu_new = true;
        in.acc[0] = sinf(tiltx); in.acc[1] = 0.12f * sinf((float)ms / 300.0f); in.acc[2] = cosf(tiltx);
        in.heading_ok = true; in.heading = 62.0f;
        in.alt_ok = true; in.alt_m = 12.0f;
        if (ms % 250 == 0) { in.env_new = true; in.temp_c = 24.0f; in.rh = 46.0f; }
        if (ms % 30 == 0) {
            float a = (float)ms / 260.0f;
            in.radar_new = true;
            in.radar.present = hand;
            in.radar.az = 0.45f * cosf(a * 0.6f); in.radar.el = 0.35f * sinf(a * 0.6f); in.radar.range_m = 0.25f;
            in.mic_new = true; in.mic_db = -38.0f;
            for (int b = 0; b < APP_BANDS; b++) { in.band[b] = fabsf(sinf((float)b * 0.5f + a * 0.3f)) * (1.0f - (float)b / 22.0f); }
        }
        app_step(&in);
        if (ms % 30 == 0) { app_render(fb, ms); }
        ms += 5;
    }
}

static void cmd(const char *a, const char *b)
{
    char x[32], y[32], *v[2] = { x, y };
    strcpy(x, a); strcpy(y, b ? b : "");
    if (!app_command(b ? 2 : 1, v)) { printf("unknown command %s %s\n", a, b ? b : ""); exit(1); }
}

int main(void)
{
    msgs = fopen("tests/build/messages.jsonl", "w");
    app_init(0);
    run(900, 0.0f, false);  shot("0_splash");
    run(2500, 0.0f, false);
    run(500, 0.5f, false);  run(400, -0.35f, false);
    cmd("inject", "tap");   run(260, 0.05f, false); shot("1_mosaic");
    cmd("scene", "air");    run(2600, 0.0f, true);  shot("2_air");
    cmd("scene", "beat");   run(1700, 0.0f, false); cmd("inject", "tap"); run(330, 0.4f, false); shot("3_beat");
    cmd("scene", "spectra"); run(2300, 0.0f, false); shot("4_spectra");
    cmd("scene", "orbit");  cmd("inject", "tap"); cmd("inject", "breath"); run(2300, 0.0f, false); shot("5_orbit");
    fclose(msgs);
    return 0;
}
