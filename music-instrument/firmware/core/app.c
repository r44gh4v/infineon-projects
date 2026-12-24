#include "app.h"
#include "gesture.h"
#include "gfx2d.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ tables */
enum { SC_MOSAIC, SC_AIR, SC_BEAT, SC_SPECTRA, SC_ORBIT, SC_COUNT };
static const char *const SCENE_NAME[SC_COUNT] = { "MOSAIC", "AIR", "BEAT", "SPECTRA", "ORBIT" };
static const char *const SCENE_HINT[SC_COUNT] = { "tilt, tap, shake", "wave over the radar", "tilt, tap, raise",
                                                  "clap, play music", "turn, lift, breathe" };
#define PACK_COUNT 5
static const char *const PACK_NAME[PACK_COUNT] = { "tick", "chip", "glass", "tape", "wood" };
#define SCALE_COUNT 5
static const uint8_t SCALE[SCALE_COUNT][8] = {      /* [0] = length */
    { 5, 0, 2, 4, 7, 9 }, { 5, 0, 3, 5, 7, 10 }, { 7, 0, 2, 3, 5, 7, 9, 10 }, { 5, 0, 2, 3, 7, 8 }, { 7, 0, 2, 4, 5, 7, 9, 11 } };

#define GW 8
#define GH 6
#define CELL 40
#define TRACKS 4
#define STEPS 16
#define TRAIL 24
#define MAX_SAT 6
#define MAX_RIPPLE 4
#define MAX_PART 40

/* ------------------------------------------------------------------ state */
static struct {
    int  scene, pack, scale, root, bpm, hue;
    bool mute_cmd, facedown, recording, have_sample;
    bool flip_tx, flip_ty, swap_t, flip_rx, flip_ry, swap_r;
    uint32_t ms, last_ms, scene_t, toast_t;
    char toast[20];
    /* inputs */
    bool centered; uint32_t boot_t;
    imu_gest_t imu;  traj_gest_t traj;  breath_t breath;  clap_t clap;
    float tx, ty, tx0, ty0;                     /* tilt, degrees; *0 = neutral pose */
    float heading; bool heading_ok;
    float alt, alt_base, lift; bool alt_init; int octave;
    float glow, lx, ly;                         /* smoothed room loudness and light direction */
    float temp, rh, mic_db, band[APP_BANDS], peak[APP_BANDS], motion[RD_NB];
    radar_target_t radar;
    float hx, hy, hr; bool hand;                /* smoothed radar position */
    uint32_t inject, quiet_until, flash_t, note_t;
    int   last_note;
    bool  btn_prev, btn_long; uint32_t btn_t;
    /* mosaic */
    float energy[GH][GW], mx, my, mvx, mvy; int cell_x, cell_y;
    struct { bool on; float x, y, r; } rip[MAX_RIPPLE];
    uint32_t roll_t; int roll_n;
    /* air */
    struct { float x, y; int hue; } trail[TRAIL]; int trail_n, air_note; bool air_on, loop_on; uint32_t trail_t;
    int loop_notes[8], loop_n, loop_i; uint32_t loop_t;
    /* beat */
    uint8_t pat[TRACKS]  [STEPS]; int step, cx, cy; uint32_t step_t, move_t;
    /* orbit */
    struct { float a, r, speed; } sat[MAX_SAT]; int nsat; uint32_t pad_t; int pad_root;
    struct { float x, y, v; int hue; } part[MAX_PART];
    uint32_t tx_t;
} S;

/* ------------------------------------------------------------------ messages */
static void send(const char *fmt, ...)
{
    char b[200];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    plat_send(b);
}

static bool muted(void) { return S.mute_cmd || S.facedown; }

/* Speakers feed the board's own mic: ignore claps for a moment after making noise. */
static void made_noise(void) { S.quiet_until = S.ms + 220; }

static void note(const char *inst, float m, float vel, float dur)
{
    if (muted()) { return; }
    S.last_note = (int)(m + 0.5f);
    S.note_t = S.ms;
    made_noise();
    send("{\"e\":\"n\",\"i\":\"%s\",\"m\":%.2f,\"v\":%.2f,\"d\":%.2f}", inst, (double)m, (double)vel, (double)dur);
}
static void drum(const char *kind, float vel)
{
    if (muted()) { return; }
    made_noise();
    send("{\"e\":\"d\",\"k\":\"%s\",\"v\":%.2f}", kind, (double)vel);
}
static void ui_snd(const char *kind, float vel)
{
    if (muted()) { return; }
    made_noise();
    send("{\"e\":\"ui\",\"k\":\"%s\",\"v\":%.2f}", kind, (double)vel);
}

void app_status(void)
{
    send("{\"e\":\"st\",\"scene\":%d,\"name\":\"%s\",\"pack\":%d,\"scale\":%d,\"root\":%d,\"bpm\":%d,\"mute\":%d,\"rec\":%d,\"smp\":%d,\"oct\":%d,\"loop\":%d}",
         S.scene, SCENE_NAME[S.scene], S.pack, S.scale, S.root, S.bpm, muted(), S.recording, S.have_sample, S.octave, S.loop_on);
}

static void toast(const char *s)
{
    snprintf(S.toast, sizeof S.toast, "%s", s);
    S.toast_t = S.ms;
}

/* degree 0 = root in the octave of C3 */
static float scale_note(int degree)
{
    const uint8_t *sc = SCALE[S.scale];
    int n = sc[0], oct = degree / n, i = degree % n;
    if (i < 0) { i += n; oct--; }
    return (float)(48 + S.root + 12 * oct + sc[1 + i]);
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float frand(void) { return (float)rand() / (float)RAND_MAX; }

/* ------------------------------------------------------------------ control */
static void set_scene(int sc)
{
    S.scene = (sc + SC_COUNT) % SC_COUNT;
    S.scene_t = S.ms;
    S.air_on = false;
    S.loop_on = false;
    send("{\"e\":\"off\"}");                     /* stop held voices on the host */
    toast(SCENE_NAME[S.scene]);
    ui_snd("scene", 0.8f);
    if (S.scene == SC_BEAT) { S.step = STEPS - 1; S.step_t = S.ms; }
    app_status();
}

static void set_pack(int p)
{
    S.pack = (p + PACK_COUNT) % PACK_COUNT;
    toast(PACK_NAME[S.pack]);
    app_status();
    note("pluck", scale_note(5), 0.7f, 0.25f);
}

static void recenter(void)
{
    S.tx0 = S.imu.tilt_x;
    S.ty0 = S.imu.tilt_y;
    S.alt_base = S.alt;
    S.mx = APP_W / 2; S.my = APP_H / 2; S.mvx = S.mvy = 0;
    toast("CENTERED");
    ui_snd("toggle", 0.8f);
}

static void start_record(void)
{
    if (S.recording) { return; }
    S.recording = true;
    toast("RECORDING");
    app_status();
    plat_record();
}

void app_sample_ready(bool ok)
{
    S.recording = false;
    S.have_sample = ok;
    toast(ok ? "SAMPLE READY" : "REC FAILED");
    app_status();
}

static void beat_default(void)
{
    memset(S.pat, 0, sizeof S.pat);
    S.pat[0][0] = S.pat[0][8] = S.pat[0][10] = 1;
    S.pat[1][4] = S.pat[1][12] = 1;
    for (int i = 0; i < STEPS; i += 2) { S.pat[2][i] = 1; }
    S.pat[3][3] = S.pat[3][11] = S.pat[3][14] = 1;
}

static void beat_random(void)
{
    memset(S.pat, 0, sizeof S.pat);
    S.pat[0][0] = 1;
    for (int i = 0; i < STEPS; i++) {
        if (i % 4 == 0 ? frand() < 0.5f : frand() < 0.12f) { S.pat[0][i] = 1; }
        if (i == 4 || i == 12 || frand() < 0.05f) { S.pat[1][i] = 1; }
        if (i % 2 == 0 ? frand() < 0.8f : frand() < 0.25f) { S.pat[2][i] = 1; }
        if (frand() < 0.22f) { S.pat[3][i] = 1; }
    }
}

void app_init(uint32_t ms)
{
    memset(&S, 0, sizeof S);
    S.ms = S.last_ms = S.scene_t = S.boot_t = ms;
    S.bpm = 100;
    S.hue = 140;
    S.scale = 1;
    S.mic_db = -90.0f;
    S.flip_tx = true;                           /* checked on the bench: board flat beside the display */
    S.mx = APP_W / 2; S.my = APP_H / 2;
    S.cell_x = S.cell_y = -1;
    imu_gest_init(&S.imu);
    traj_gest_init(&S.traj);
    clap_init(&S.clap);
    beat_default();
    S.nsat = 2;
    S.sat[0].r = 38; S.sat[0].speed = 1.0f;
    S.sat[1].r = 62; S.sat[1].speed = 0.75f; S.sat[1].a = 2.0f;
}

void app_leds(bool rgb[3], bool *led1, bool *led2)
{
    static const uint8_t col[6] = { 4, 6, 2, 3, 1, 5 };       /* R Y G C B M */
    bool lit = S.ms - S.note_t < 120 && !muted();
    int c = col[((S.last_note % 12) + 12) % 12 / 2];
    rgb[0] = lit && (c & 4); rgb[1] = lit && (c & 2); rgb[2] = lit && (c & 1);
    *led1 = !muted() && ((S.ms % (uint32_t)(60000 / S.bpm)) < 80);
    *led2 = S.hand;
}

static int parse_name(const char *s, const char *const *names, int n)
{
    for (int i = 0; i < n; i++) {
        const char *a = s, *b = names[i];
        while (*a && *b && (*a | 32) == (*b | 32)) { a++; b++; }
        if (!*a && !*b) { return i; }
    }
    if (*s >= '0' && *s <= '9') { return atoi(s); }
    return -1;
}

bool app_command(int argc, char **argv)
{
    const char *c = argv[0], *a = argc > 1 ? argv[1] : "";
    if (!strcmp(c, "scene")) {
        int v = !strcmp(a, "next") || !*a ? S.scene + 1 : parse_name(a, SCENE_NAME, SC_COUNT);
        if (v < 0) { return false; }
        set_scene(v);
    } else if (!strcmp(c, "pack")) {
        int v = !strcmp(a, "next") || !*a ? S.pack + 1 : parse_name(a, PACK_NAME, PACK_COUNT);
        if (v < 0) { return false; }
        set_pack(v);
    } else if (!strcmp(c, "scale")) {
        S.scale = (!strcmp(a, "next") || !*a ? S.scale + 1 : abs(atoi(a))) % SCALE_COUNT;
        app_status();
    } else if (!strcmp(c, "root") && *a) {
        S.root = abs(atoi(a)) % 12;
        app_status();
    } else if (!strcmp(c, "bpm") && *a) {
        S.bpm = (int)clampf((float)atoi(a), 40, 220);
        app_status();
    } else if (!strcmp(c, "mute")) {
        S.mute_cmd = *a ? atoi(a) != 0 : !S.mute_cmd;
        if (S.mute_cmd) { send("{\"e\":\"off\"}"); }
        toast(S.mute_cmd ? "MUTE" : "SOUND ON");
        app_status();
    } else if (!strcmp(c, "recenter")) {
        recenter();
    } else if (!strcmp(c, "flip")) {
        bool *f = !strcmp(a, "tx") ? &S.flip_tx : !strcmp(a, "ty") ? &S.flip_ty : !strcmp(a, "tswap") ? &S.swap_t :
                  !strcmp(a, "rx") ? &S.flip_rx : !strcmp(a, "ry") ? &S.flip_ry : !strcmp(a, "rswap") ? &S.swap_r : NULL;
        if (!f) { return false; }
        *f = !*f;
        send("{\"e\":\"log\",\"m\":\"flip %s = %d\"}", a, *f);
    } else if (!strcmp(c, "inject")) {
        static const char *const G[] = { "tap", "shake", "facedown", "faceup", "swipel", "swiper", "swipeu", "swiped",
                                         "push", "pull", "cw", "ccw", "clap", "breath" };
        int v = parse_name(a, G, 14);
        if (v < 0 || v > 13) { return false; }
        S.inject |= 1u << v;
    } else if (!strcmp(c, "clear")) {
        memset(S.pat, 0, sizeof S.pat);
        S.nsat = 0;
    } else if (!strcmp(c, "rec")) {
        start_record();
    } else if (!strcmp(c, "st")) {
        app_status();
    } else {
        return false;
    }
    return true;
}

/* ------------------------------------------------------------------ MOSAIC */
static int cell_degree(int x, int y) { return x + (GH - 1 - y) * 2; }

static void cell_hit(int x, int y, float vel, bool sound)
{
    if (x < 0 || x >= GW || y < 0 || y >= GH) { return; }
    S.energy[y][x] = 1.0f;
    if (sound) { note("pluck", scale_note(cell_degree(x, y)) + 12 * S.octave, vel, 0.22f); }
}

static void mosaic_ripple(float x, float y)
{
    for (int i = 0; i < MAX_RIPPLE; i++) {
        if (!S.rip[i].on) { S.rip[i].on = true; S.rip[i].x = x; S.rip[i].y = y; S.rip[i].r = 0; return; }
    }
}

static void mosaic_step(uint32_t g, float dt)
{
    float ax = clampf(S.tx / 30.0f, -1.5f, 1.5f), ay = clampf(S.ty / 30.0f, -1.5f, 1.5f);
    ax -= clampf(ax, -0.04f, 0.04f);            /* ~1 degree of slack, without a jump at its edge */
    ay -= clampf(ay, -0.04f, 0.04f);
    S.mvx += ax * 4200.0f * dt; S.mvy += ay * 4200.0f * dt;
    float drag = 1.0f - clampf(6.0f * dt, 0, 1);
    S.mvx *= drag; S.mvy *= drag;
    S.mx += S.mvx * dt; S.my += S.mvy * dt;
    float speed = sqrtf(S.mvx * S.mvx + S.mvy * S.mvy);
    bool bumped = false;
    if (S.mx < 8)          { S.mx = 8;          bumped |= S.mvx < -90; S.mvx = -S.mvx * 0.45f; }
    if (S.mx > APP_W - 9)  { S.mx = APP_W - 9;  bumped |= S.mvx > 90;  S.mvx = -S.mvx * 0.45f; }
    if (S.my < 8)          { S.my = 8;          bumped |= S.mvy < -90; S.mvy = -S.mvy * 0.45f; }
    if (S.my > APP_H - 9)  { S.my = APP_H - 9;  bumped |= S.mvy > 90;  S.mvy = -S.mvy * 0.45f; }
    if (bumped) { drum("thud", clampf(speed / 500.0f, 0.2f, 1.0f)); }

    int cx = (int)S.mx / CELL, cy = (int)S.my / CELL;
    if (cx != S.cell_x || cy != S.cell_y) {
        bool first = S.cell_x < 0;
        S.cell_x = cx; S.cell_y = cy;
        if (!first) { cell_hit(cx, cy, clampf(0.35f + speed / 600.0f, 0, 1), true); }
    }

    if (g & G_TAP) {
        S.energy[cy][cx] = 1.0f;
        for (int i = 0; i < 3; i++) { note("pluck", scale_note(cell_degree(cx, cy) + 2 * i) + 12 * S.octave, 0.8f, 0.5f); }
        mosaic_ripple(S.mx, S.my);
    }
    if (g & G_SHAKE) { S.roll_n = 14; S.roll_t = S.ms; }
    if (S.roll_n && S.ms >= S.roll_t) {
        int x = rand() % GW, y = rand() % GH;
        cell_hit(x, y, 0.5f + 0.4f * frand(), true);
        if (!(S.roll_n & 1)) { drum("hat", 0.5f); }
        S.roll_n--;
        S.roll_t = S.ms + 60;
    }
    if (g & G_CLAP) { for (int i = 0; i < 10; i++) { S.energy[rand() % GH][rand() % GW] = 1.0f; } drum("clap", 0.6f); }
    if (g & (G_SWIPE_L | G_SWIPE_R)) {
        S.hue += (g & G_SWIPE_R) ? 43 : -43;
        S.scale = (S.scale + ((g & G_SWIPE_R) ? 1 : SCALE_COUNT - 1)) % SCALE_COUNT;
        ui_snd("swoosh", 0.8f);
        app_status();
    }
    if (g & G_PUSH) { mosaic_ripple(APP_W / 2, APP_H / 2); drum("kick", 1.0f); }

    for (int i = 0; i < MAX_RIPPLE; i++) {
        if (!S.rip[i].on) { continue; }
        float r0 = S.rip[i].r;
        S.rip[i].r += 260.0f * dt;
        for (int y = 0; y < GH; y++) {
            for (int x = 0; x < GW; x++) {
                float d = hypotf((float)(x * CELL + CELL / 2) - S.rip[i].x, (float)(y * CELL + CELL / 2) - S.rip[i].y);
                if (d >= r0 && d < S.rip[i].r) { S.energy[y][x] = 0.8f; }
            }
        }
        if (S.rip[i].r > 420) { S.rip[i].on = false; }
    }
    for (int y = 0; y < GH; y++) {
        for (int x = 0; x < GW; x++) {
            S.energy[y][x] *= 1.0f - clampf(3.0f * dt, 0, 1);
            if (S.energy[y][x] < 0.03f) { S.energy[y][x] = 0; }
        }
    }
}

static void block(gfx_canvas_t *c, int x, int y, int w, int h, uint16_t col)      /* rounded tile */
{
    gfx_fill_rect(c, x + 2, y, w - 4, h, col);
    gfx_fill_rect(c, x, y + 2, 2, h - 4, col);
    gfx_fill_rect(c, x + w - 2, y + 2, 2, h - 4, col);
}

static void mosaic_render(gfx_canvas_t *c)
{
    /* Tilt moves a light across the board: the side you lower lights up and shifts colour at once. */
    for (int y = 0; y < GH; y++) {
        for (int x = 0; x < GW; x++) {
            float e = S.energy[y][x];
            float side = S.lx * ((float)x - 3.5f) / 3.5f + S.ly * ((float)y - 2.5f) / 2.5f;
            uint8_t h = (uint8_t)(int)((float)(S.hue + cell_degree(x, y) * 7) + side * 26.0f);
            float lit = clampf(88.0f + side * 85.0f, 22, 200) + S.glow;
            uint8_t v = (uint8_t)clampf(lit + e * (255.0f - lit), 0, 255) & 0xF8u;   /* finer steps are invisible but cost a redraw */
            h &= 0xFEu;
            block(c, x * CELL + 2, y * CELL + 2, CELL - 4, CELL - 4, gfx_hsv565(h, (uint8_t)(235 - e * 110), v));
            if (e > 0.6f) { gfx_rect(c, x * CELL + 7, y * CELL + 7, CELL - 14, CELL - 14, 0xFFFF); }
        }
    }
    for (int i = 0; i < MAX_RIPPLE; i++) {
        if (S.rip[i].on) { gfx_circle(c, (int)S.rip[i].x, (int)S.rip[i].y, (int)S.rip[i].r, 0xFFFF); }
    }
    gfx_fill_circle(c, (int)S.mx, (int)S.my, 12, 0x0000);
    gfx_fill_circle(c, (int)S.mx, (int)S.my, 10, 0xFFFF);
    gfx_fill_circle(c, (int)S.mx, (int)S.my, 5, gfx_hsv565((uint8_t)(S.hue + 128), 220, 255));
}

/* ------------------------------------------------------------------ AIR */
static void air_step(uint32_t g)
{
    if (S.hand) {
        int degree = (int)clampf((S.hx + 0.8f) / 1.6f * 14.0f, 0, 13.99f);
        float tone = clampf((S.hy + 0.6f) / 1.2f, 0, 1);
        float depth = clampf((S.hr - 0.08f) / 0.55f, 0, 1);
        float m = scale_note(degree + 5) + 12 * S.octave;
        if (degree != S.air_note) {
            S.air_note = degree;
            ui_snd("tick", 0.35f);
            S.last_note = (int)m; S.note_t = S.ms;
            if (S.loop_n < 8) { S.loop_n++; } else { memmove(S.loop_notes, S.loop_notes + 1, 7 * sizeof(int)); }
            S.loop_notes[S.loop_n - 1] = degree + 5;
        }
        if (S.radar.present && !muted() && S.ms - S.tx_t >= 33) {
            S.tx_t = S.ms;
            S.air_on = true;
            made_noise();
            send("{\"e\":\"air\",\"on\":1,\"m\":%.2f,\"c\":%.2f,\"a\":%.2f,\"r\":%.2f}",
                 (double)m, (double)tone, (double)(1.0f - 0.55f * depth), (double)depth);
        }
        if (S.ms - S.trail_t >= 30) {
            S.trail_t = S.ms;
            if (S.trail_n < TRAIL) { S.trail_n++; }
            memmove(S.trail + 1, S.trail, (size_t)(S.trail_n - 1) * sizeof S.trail[0]);
            S.trail[0].x = APP_W / 2 + clampf(S.hx / 0.8f, -1, 1) * 145.0f;
            S.trail[0].y = APP_H / 2 - clampf(S.hy / 0.7f, -1, 1) * 95.0f;
            S.trail[0].hue = S.hue + degree * 12;
        }
    } else {
        if (S.air_on) { S.air_on = false; send("{\"e\":\"air\",\"on\":0}"); }
        if (S.trail_n && S.ms - S.trail_t >= 30) { S.trail_t = S.ms; S.trail_n--; }
        S.air_note = -1;
    }
    if (g & G_PUSH)    { drum("kick", 1.0f); S.flash_t = S.ms; }
    if (g & G_PULL)    { drum("clap", 0.8f); }
    if (g & G_SWIPE_R) { set_pack(S.pack + 1); ui_snd("swoosh", 0.7f); }
    if (g & G_SWIPE_L) { set_pack(S.pack - 1); ui_snd("swoosh", 0.7f); }
    if (g & G_SWIPE_U) { S.octave = S.octave < 2 ? S.octave + 1 : 2; toast("OCTAVE UP"); app_status(); }
    if (g & G_SWIPE_D) { S.octave = S.octave > -1 ? S.octave - 1 : -1; toast("OCTAVE DOWN"); app_status(); }
    if (g & (G_CIRCLE_CW | G_CIRCLE_CC)) {
        S.loop_on = !S.loop_on && S.loop_n > 1;
        S.loop_i = 0; S.loop_t = S.ms;
        toast(S.loop_on ? "LOOP ON" : "LOOP OFF");
        ui_snd("toggle", 0.8f);
        app_status();
    }
    if (g & (G_TAP | G_SHAKE)) { note("pluck", scale_note((S.air_note < 0 ? 5 : S.air_note + 5)) + 12, 0.8f, 0.6f); }
    if (S.loop_on && S.ms >= S.loop_t) {
        S.loop_t = S.ms + (uint32_t)(60000 / S.bpm / 2);
        note("pluck", scale_note(S.loop_notes[S.loop_i % S.loop_n]) + 12 * S.octave, 0.55f, 0.18f);
        S.loop_i++;
    }
}

static void air_render(gfx_canvas_t *c)
{
    for (int i = 0; i < 14; i++) {
        int x = 15 + i * 290 / 14;
        gfx_fill_rect(c, x + 8, 20, 3, 190, gfx_hsv565((uint8_t)(S.hue + i * 12), 200, i == S.air_note ? 200 : 45));
    }
    for (int i = S.trail_n - 1; i >= 0; i--) {
        int r = i == 0 ? (int)clampf(34.0f - S.hr * 36.0f, 10, 30) : 2 + (TRAIL - i) / 4;
        gfx_fill_circle(c, (int)S.trail[i].x, (int)S.trail[i].y, r, gfx_hsv565((uint8_t)S.trail[i].hue, 230, (uint8_t)(255 - i * 8)));
    }
    if (S.hand && S.trail_n) {
        gfx_circle(c, (int)S.trail[0].x, (int)S.trail[0].y, (int)clampf(40.0f - S.hr * 36.0f, 14, 36), 0xFFFF);
    } else {
        gfx_draw_text(c, 52, 100, "HOLD A HAND OVER", 0xFFFF, 0, 2, false);
        gfx_draw_text(c, 100, 122, "THE RADAR", 0xFFFF, 0, 2, false);
    }
    for (int k = 2; k < 21; k++) {                 /* what the radar sees, per distance */
        int h = (int)clampf(log10f(1.0f + S.motion[k] / 200.0f) * 10.0f, 1, 24);
        gfx_fill_rect(c, 8 + (k - 2) * 16, APP_H - 2 - h, 12, h, gfx_hsv565((uint8_t)(S.hue + 96), 200, 150));
    }
    if (S.loop_on) { gfx_draw_text(c, 4, 4, "LOOP", 0xFFE0, 0, 2, false); }
}

/* ------------------------------------------------------------------ BEAT */
static const char *const TRACK_DRUM[3] = { "kick", "snare", "hat" };

static void beat_step_fn(uint32_t g)
{
    uint32_t period = (uint32_t)(15000 / S.bpm);
    if (S.ms - S.step_t >= period) {
        S.step_t = (S.ms - S.step_t > 4 * period) ? S.ms : S.step_t + period;
        S.step = (S.step + 1) % STEPS;
        for (int t = 0; t < 3; t++) { if (S.pat[t][S.step]) { drum(TRACK_DRUM[t], t == 2 ? 0.55f : 0.9f); } }
        if (S.pat[3][S.step]) { note("pluck", scale_note((S.step * 3) % 8) + 12 * S.octave + 12, 0.65f, 0.14f); }
    }
    /* tilt is a joystick: further tilt repeats faster */
    float ax = fabsf(S.tx), ay = fabsf(S.ty), mag = ax > ay ? ax : ay;
    if (mag > 14.0f && S.ms >= S.move_t) {
        if (ax > ay) { S.cx = (S.cx + (S.tx > 0 ? 1 : STEPS - 1)) % STEPS; }
        else         { S.cy = (S.cy + (S.ty > 0 ? 1 : TRACKS - 1)) % TRACKS; }
        ui_snd("tick", 0.5f);
        S.move_t = S.ms + (uint32_t)clampf(340.0f - (mag - 14.0f) * 9.0f, 110, 340);
    } else if (mag < 9.0f) {
        S.move_t = S.ms;
    }
    if (g & G_TAP) {
        S.pat[S.cy][S.cx] ^= 1;
        ui_snd(S.pat[S.cy][S.cx] ? "toggle" : "tick", 1.0f);
    }
    if (g & G_SHAKE) { beat_random(); toast("NEW PATTERN"); ui_snd("swoosh", 0.8f); }
    if (g & G_PUSH)  { for (int i = 12; i < STEPS; i++) { S.pat[1][i] = 1; } toast("FILL"); }
    if (g & G_PULL)  { beat_default(); toast("RESET"); }
    if (g & (G_SWIPE_L | G_SWIPE_R)) { set_pack(S.pack + ((g & G_SWIPE_R) ? 1 : -1)); }
}

static void beat_render(gfx_canvas_t *c)
{
    static const uint8_t hue[TRACKS] = { 0, 28, 110, 190 };
    static const char *const label[TRACKS] = { "KICK", "SNARE", "HAT", "NOTE" };
    char b[24];
    snprintf(b, sizeof b, "%d BPM", S.bpm);
    gfx_draw_text(c, 8, 8, b, 0xFFFF, 0, 2, false);
    gfx_draw_text(c, 200, 8, label[S.cy], gfx_hsv565(hue[S.cy], 200, 255), 0, 2, false);
    for (int t = 0; t < TRACKS; t++) {
        for (int s = 0; s < STEPS; s++) {
            bool on = S.pat[t][s], head = s == S.step;
            uint8_t v = on ? (head ? 255 : 170) : (head ? 80 : (s % 4 == 0 ? 42 : 26));
            block(c, s * 20 + 1, 36 + t * 50, 18, 46, gfx_hsv565(hue[t], (uint8_t)(on && head ? 90 : 230), v));
        }
    }
    gfx_rect(c, S.cx * 20, 35 + S.cy * 50, 20, 48, 0xFFFF);
    gfx_rect(c, S.cx * 20 + 1, 36 + S.cy * 50, 18, 46, 0xFFFF);
}

/* ------------------------------------------------------------------ SPECTRA */
static void spectra_step(uint32_t g, float dt)
{
    for (int i = 0; i < APP_BANDS; i++) {
        S.peak[i] -= 0.5f * dt;
        if (S.band[i] > S.peak[i]) { S.peak[i] = S.band[i]; }
    }
    int degree = (int)clampf((S.tx + 40.0f) / 80.0f * 12.0f, 0, 11.99f);
    if (g & G_TAP) {
        if (S.have_sample) { note("sample", 60.0f + (scale_note(degree + 5) - scale_note(5)) - 5.0f * (S.ty > 15), 1.0f, 1.2f); }
        else { note("pluck", scale_note(degree + 5) + 12, 0.8f, 0.4f); }
    }
    if (g & G_CLAP)  { S.flash_t = S.ms; drum("clap", 0.7f); S.hue += 37; }
    if (g & G_SHAKE) { drum("snare", 0.8f); S.hue += 85; }
    if (g & (G_SWIPE_L | G_SWIPE_R)) { set_pack(S.pack + ((g & G_SWIPE_R) ? 1 : -1)); }
}

static void spectra_render(gfx_canvas_t *c)
{
    bool flash = S.ms - S.flash_t < 90;
    for (int i = 0; i < APP_BANDS; i++) {
        int lit = (int)(S.band[i] * 12.0f + 0.5f), pk = (int)(clampf(S.peak[i], 0, 1) * 11.0f + 0.5f);
        for (int j = 0; j < 12; j++) {
            uint8_t h = (uint8_t)(S.hue + i * 9 + j * 5);
            uint16_t col = j < lit ? gfx_hsv565(h, flash ? 40 : 230, 255) : gfx_hsv565(h, 220, flash ? 90 : 24);
            if (j == pk && S.peak[i] > 0.08f) { col = 0xFFFF; }
            block(c, i * 20 + 1, (11 - j) * 18 + 1, 18, 16, col);
        }
    }
    const char *msg = S.recording ? "RECORDING..." : S.have_sample ? "TAP: PLAY YOUR SAMPLE" : "HOLD SW1: SAMPLE MIC";
    gfx_draw_text(c, 160 - (int)strlen(msg) * 6, 221, msg, S.recording ? 0xF800 : 0xFFFF, 0, 2, false);
}

/* ------------------------------------------------------------------ ORBIT */
static void spawn_particles(int n)
{
    for (int i = 0; i < MAX_PART && n; i++) {
        if (S.part[i].v > 0) { continue; }
        S.part[i].x = 20 + frand() * 280; S.part[i].y = 238; S.part[i].v = 40 + frand() * 90;
        S.part[i].hue = S.hue + rand() % 80; n--;
    }
}

static void orbit_step(uint32_t g, float dt)
{
    /* compass picks the key, walking the circle of fifths so neighbours sound related */
    if (S.heading_ok) {
        float sector = S.heading / 30.0f;
        int idx = ((int)(sector + 0.5f)) % 12, root = (idx * 7) % 12;
        if (root != S.root && fabsf(sector - roundf(sector)) < 0.38f) { S.root = root; ui_snd("tick", 0.7f); app_status(); }
    }
    static const int chord[4] = { 0, 2, 4, 7 };
    float cutoff = clampf(0.45f + S.ty / 80.0f, 0.05f, 1.0f);
    if (!muted() && S.ms - S.pad_t >= 120) {
        S.pad_t = S.ms;
        float o = (float)(12 * S.octave);
        send("{\"e\":\"pad\",\"m\":[%.0f,%.0f,%.0f,%.0f],\"c\":%.2f,\"a\":%.2f,\"s\":%.2f}",
             (double)(scale_note(chord[0]) + o), (double)(scale_note(chord[1]) + o), (double)(scale_note(chord[2]) + o),
             (double)(scale_note(chord[3]) + o), (double)cutoff, 0.55, (double)S.breath.strength);
    }
    float base = 6.2831853f * (float)S.bpm / 60.0f / 4.0f;
    for (int i = 0; i < S.nsat; i++) {
        S.sat[i].a += base * S.sat[i].speed * dt;
        if (S.sat[i].a >= 6.2831853f) {
            S.sat[i].a -= 6.2831853f;
            note("pluck", scale_note(chord[i % 4] + 5 + (int)(S.sat[i].r / 25.0f)) + 12 * S.octave, 0.5f, 0.5f);
        }
    }
    if ((g & G_TAP) && S.nsat < MAX_SAT) {
        S.sat[S.nsat].a = 6.2f; S.sat[S.nsat].r = 28.0f + (float)S.nsat * 11.0f; S.sat[S.nsat].speed = 0.5f + frand(); S.nsat++;
        ui_snd("toggle", 0.8f);
    }
    if (g & G_SHAKE) { S.nsat = 0; ui_snd("swoosh", 1.0f); spawn_particles(30); }
    if (g & G_BREATH) { drum("swell", 0.9f); spawn_particles(25); }
    if (S.breath.strength > 0.2f && rand() % 8 == 0) { spawn_particles(1); }
    if (g & (G_SWIPE_L | G_SWIPE_R)) { set_pack(S.pack + ((g & G_SWIPE_R) ? 1 : -1)); }
}

static void orbit_render(gfx_canvas_t *c)
{
    static const char *const NAME[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    int cx = APP_W / 2, cy = APP_H / 2;
    for (int i = 0; i < MAX_PART; i++) {
        if (S.part[i].v > 0) { gfx_fill_rect(c, (int)S.part[i].x, (int)S.part[i].y, 3, 5, gfx_hsv565((uint8_t)S.part[i].hue, 120, 255)); }
    }
    for (int i = 0; i < 12; i++) {
        float a = ((float)i * 30.0f - (S.heading_ok ? S.heading : 0.0f) - 90.0f) * 0.01745329f;
        int x = cx + (int)(cosf(a) * 100.0f), y = cy + (int)(sinf(a) * 100.0f);
        bool on = (i * 7) % 12 == S.root;
        gfx_fill_circle(c, x, y, on ? 16 : 9, gfx_hsv565((uint8_t)(S.hue + i * 21), on ? 140 : 230, on ? 255 : 110));
        if (on) { gfx_draw_text(c, x - (int)strlen(NAME[S.root]) * 6 + 1, y - 7, NAME[S.root], 0x0000, 0, 2, false); }
    }
    for (int i = 0; i < S.nsat; i++) {
        gfx_circle(c, cx, cy, (int)S.sat[i].r, gfx_hsv565((uint8_t)(S.hue + i * 30), 180, 60));
        float a = S.sat[i].a - 1.5707963f;
        gfx_fill_circle(c, cx + (int)(cosf(a) * S.sat[i].r), cy + (int)(sinf(a) * S.sat[i].r), 5,
                        gfx_hsv565((uint8_t)(S.hue + i * 30), 120, 255));
    }
    float pulse = 0.5f + 0.5f * sinf((float)S.ms / 600.0f);
    gfx_fill_circle(c, cx, cy, 8 + (int)(pulse * 4.0f + S.breath.strength * 14.0f), gfx_hsv565((uint8_t)S.hue, 160, 230));
    char b[24];
    snprintf(b, sizeof b, "%+.1fm", (double)S.lift);
    gfx_draw_text(c, 4, 4, b, 0xC618, 0, 1, false);
    snprintf(b, sizeof b, "%.0f%%RH", (double)S.rh);
    gfx_draw_text(c, 282, 4, b, 0xC618, 0, 1, false);
}

/* ------------------------------------------------------------------ step */
void app_step(const app_in_t *in)
{
    S.ms = in->ms;
    float dt = clampf((float)(in->ms - S.last_ms) / 1000.0f, 0, 0.1f);
    S.last_ms = in->ms;
    uint32_t g = S.inject;
    S.inject = 0;

    if (in->imu_new) {
        g |= imu_gest_step(&S.imu, in->ms, in->acc, in->gyr);
        /* whatever pose the board rests in shortly after boot counts as level (SW1 long re-centres) */
        if (!S.centered && in->ms - S.boot_t > 1500 && in->acc[2] > 0.7f) {
            S.centered = true;
            S.tx0 = S.imu.tilt_x; S.ty0 = S.imu.tilt_y;
            S.mx = APP_W / 2; S.my = APP_H / 2; S.mvx = S.mvy = 0;
        }
        float x = S.imu.tilt_x - S.tx0, y = S.imu.tilt_y - S.ty0;
        if (S.swap_t) { float t = x; x = y; y = t; }
        S.tx = S.flip_tx ? -x : x;
        S.ty = S.flip_ty ? -y : y;
    }
    float k = clampf(28.0f * dt, 0, 1);         /* ~35 ms: hides sensor noise, not motion */
    S.lx += k * (clampf(S.tx / 25.0f, -1, 1) - S.lx);
    S.ly += k * (clampf(S.ty / 25.0f, -1, 1) - S.ly);
    float room = clampf((S.mic_db + 50.0f) * 1.4f, 0, 45);
    S.glow += clampf((room > S.glow ? 20.0f : 2.5f) * dt, 0, 1) * (room - S.glow);
    if (in->heading_ok) {
        float d = in->heading - S.heading;
        while (d > 180) { d -= 360; }
        while (d < -180) { d += 360; }
        S.heading = fmodf(S.heading + (S.heading_ok ? 0.15f * d : d) + 360.0f, 360.0f);
        S.heading_ok = true;
    }
    if (in->alt_ok) {
        if (!S.alt_init) { S.alt = S.alt_base = in->alt_m; S.alt_init = true; }
        S.alt += 0.12f * (in->alt_m - S.alt);
        S.lift = S.alt - S.alt_base;
        S.alt_base += 0.0008f * S.lift;           /* weather drift: forget slowly */
    }
    if (in->env_new) {
        S.temp = in->temp_c;
        S.rh = in->rh;
        g |= breath_step(&S.breath, in->ms, in->rh);
    }
    if (in->mic_new) {
        S.mic_db = in->mic_db;
        memcpy(S.band, in->band, sizeof S.band);
        uint32_t c = clap_step(&S.clap, in->ms, in->mic_db);
        if (in->ms >= S.quiet_until) { g |= c; }
    }
    if (in->radar_new) {
        S.radar = in->radar;
        float x = in->radar.az, y = in->radar.el;
        if (S.swap_r) { float t = x; x = y; y = t; }
        if (S.flip_rx) { x = -x; }
        if (S.flip_ry) { y = -y; }
        if (in->radar.present) {
            if (!S.hand) { S.hx = x; S.hy = y; S.hr = in->radar.range_m; S.hand = true; }
            S.hx += 0.45f * (x - S.hx); S.hy += 0.45f * (y - S.hy); S.hr += 0.45f * (in->radar.range_m - S.hr);
        } else {
            S.hand = false;
        }
        g |= traj_gest_step(&S.traj, in->ms, in->radar.present, x, y, in->radar.range_m);
        if (in->radar_motion) { memcpy(S.motion, in->radar_motion, sizeof S.motion); }
    }

    /* button: short = next scene, long = scene action */
    if (in->btn && !S.btn_prev) { S.btn_t = in->ms; S.btn_long = false; }
    if (in->btn && !S.btn_long && in->ms - S.btn_t > 600) {
        S.btn_long = true;
        if (S.scene == SC_SPECTRA) { start_record(); }
        else if (S.scene == SC_BEAT) { memset(S.pat, 0, sizeof S.pat); toast("CLEARED"); }
        else { recenter(); }
    }
    if (!in->btn && S.btn_prev && !S.btn_long && in->ms - S.btn_t > 25) { set_scene(S.scene + 1); }
    S.btn_prev = in->btn;

    if (g & G_FACEDOWN) { S.facedown = true; send("{\"e\":\"off\"}"); app_status(); }
    if (g & G_FACEUP)   { S.facedown = false; app_status(); ui_snd("toggle", 0.8f); }
    static const char *const GN[14] = { "tap", "shake", "facedown", "faceup", "swipe_l", "swipe_r", "swipe_u", "swipe_d",
                                        "push", "pull", "circle_cw", "circle_ccw", "clap", "breath" };
    for (int i = 0; i < 14; i++) { if (g & (1u << i)) { send("{\"e\":\"g\",\"k\":\"%s\"}", GN[i]); } }

    /* height: octave with hysteresis (BEAT uses it for tempo instead) */
    if (S.scene == SC_BEAT) {
        static float held;
        if (fabsf(S.lift - held) > 0.08f) {
            held = S.lift;
            int bpm = (int)clampf(100.0f + (fabsf(held) < 0.15f ? 0.0f : held * 100.0f), 60, 180);
            if (in->alt_ok && bpm != S.bpm) { S.bpm = bpm; app_status(); }
        }
    } else if (in->alt_ok) {
        int want = S.octave;
        if (S.lift > 0.35f) { want = 1; }
        else if (S.lift < -0.30f) { want = -1; }
        else if (fabsf(S.lift) < 0.18f && fabsf(S.lift) > 0.0f) { want = 0; }
        static int last_want;
        if (want != last_want) { last_want = want; S.octave = want; ui_snd("toggle", 0.6f); app_status(); }
    }

    switch (S.scene) {
        case SC_MOSAIC:  mosaic_step(g, dt); break;
        case SC_AIR:     air_step(g); break;
        case SC_BEAT:    beat_step_fn(g); break;
        case SC_SPECTRA: spectra_step(g, dt); break;
        default:         orbit_step(g, dt); break;
    }
    for (int i = 0; i < MAX_PART; i++) {
        if (S.part[i].v > 0) { S.part[i].y -= S.part[i].v * dt; if (S.part[i].y < 0) { S.part[i].v = 0; } }
    }
}

/* ------------------------------------------------------------------ render */
static void splash(gfx_canvas_t *c, uint32_t t)
{
    gfx_clear(c, 0);
    for (int i = 0; i < 24; i++) {
        int x = 16 + (i % 8) * 36, y = 24 + (i / 8) * 36;
        if (t > (uint32_t)i * 30) { block(c, x, y, 32, 32, gfx_hsv565((uint8_t)(i * 11 + t / 12), 230, 255)); }
    }
    gfx_draw_text(c, 40, 148, "TESSERA", 0xFFFF, 0, 6, false);
    gfx_draw_text(c, 70, 204, "PSOC EDGE E84 SOUND TOY", 0x8410, 0, 1, false);
}

void app_render(uint16_t *fb, uint32_t ms)
{
    gfx_canvas_t c = { fb, APP_W, APP_H };
    static uint32_t boot_ms;
    static bool booted;
    if (!booted) { boot_ms = ms; booted = true; }
    if (ms - boot_ms < 1800) { splash(&c, ms - boot_ms); return; }

    gfx_clear(&c, 0);
    switch (S.scene) {
        case SC_MOSAIC:  mosaic_render(&c); break;
        case SC_AIR:     air_render(&c); break;
        case SC_BEAT:    beat_render(&c); break;
        case SC_SPECTRA: spectra_render(&c); break;
        default:         orbit_render(&c); break;
    }
    if (S.toast[0] && ms - S.toast_t < 1100) {
        int w = (int)strlen(S.toast) * 18 + 20;
        bool scene_toast = !strcmp(S.toast, SCENE_NAME[S.scene]);
        gfx_fill_rect(&c, 160 - w / 2, 96, w, scene_toast ? 52 : 37, 0x0000);
        gfx_rect(&c, 160 - w / 2, 96, w, scene_toast ? 52 : 37, 0xFFFF);
        gfx_draw_text(&c, 160 - (int)strlen(S.toast) * 9 + 1, 104, S.toast, 0xFFFF, 0, 3, false);
        if (scene_toast) {
            const char *h = SCENE_HINT[S.scene];
            gfx_draw_text(&c, 160 - (int)strlen(h) * 3, 134, h, 0xC618, 0, 1, false);
        }
    }
    if (S.facedown || S.mute_cmd) { gfx_draw_text(&c, 280, 228, "MUTE", 0xF800, 0, 1, false); }
}
