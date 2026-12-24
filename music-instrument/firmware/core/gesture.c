#include "gesture.h"
#include <math.h>
#include <string.h>

#define RAD2DEG 57.2957795f

void imu_gest_init(imu_gest_t *g) { memset(g, 0, sizeof *g); }

uint32_t imu_gest_step(imu_gest_t *g, uint32_t ms, const float a[3], const float w[3])
{
    uint32_t ev = 0;
    if (!g->init) { memcpy(g->lp, a, sizeof g->lp); g->last_ms = ms; g->init = true; }
    float dt = (float)(ms - g->last_ms) * 0.001f / RAD2DEG;
    g->last_ms = ms;
    if (dt < 0.03f / RAD2DEG) {        /* turn gravity with the board: dg/dt = g x w */
        float x = g->lp[0], y = g->lp[1], z = g->lp[2];
        g->lp[0] += dt * (y * w[2] - z * w[1]);
        g->lp[1] += dt * (z * w[0] - x * w[2]);
        g->lp[2] += dt * (x * w[1] - y * w[0]);
    }
    float hp[3], mag = 0.0f;
    int axis = 0;
    for (int i = 0; i < 3; i++) {
        hp[i] = a[i] - g->lp[i];
        g->lp[i] += 0.04f * (a[i] - g->lp[i]);
        mag += hp[i] * hp[i];
        if (fabsf(hp[i]) > fabsf(hp[axis])) { axis = i; }
    }
    mag = sqrtf(mag);

    /* shake: four strong direction reversals on one axis within 700 ms */
    int sign = hp[axis] > 0 ? 1 : -1;
    if (fabsf(hp[axis]) > 0.8f && (sign != g->rev_sign || axis != g->rev_axis)) {
        if (axis != g->rev_axis) { memset(g->rev_t, 0, sizeof g->rev_t); }
        g->rev_axis = axis;
        g->rev_sign = sign;
        if (ms - g->rev_t[0] > 40) {
            g->rev_t[3] = g->rev_t[2]; g->rev_t[2] = g->rev_t[1]; g->rev_t[1] = g->rev_t[0];
            g->rev_t[0] = ms;
            if (g->rev_t[3] && ms - g->rev_t[3] < 700 && ms >= g->shake_block) {
                ev |= G_SHAKE;
                g->shake_block = ms + 900;
                g->tap_block = ms + 900;
                g->spike_t = 0;
                memset(g->rev_t, 0, sizeof g->rev_t);
            }
        }
    }

    /* tap: a short spike that has died out 120 ms later (a shake keeps going) */
    if (mag > 0.6f && !g->spike_t && ms >= g->tap_block) { g->spike_t = ms; g->tap_block = ms + 280; }
    if (g->spike_t && ms - g->spike_t >= 120) {
        bool shaking = g->rev_t[1] && ms - g->rev_t[1] < 300;
        if (mag < 0.35f && !shaking) { ev |= G_TAP; }
        g->spike_t = 0;
    }

    /* face down / up with hold time */
    if (!g->facedown && g->lp[2] < -0.7f) {
        if (!g->fd_since) { g->fd_since = ms; }
        if (ms - g->fd_since > 350) { g->facedown = true; ev |= G_FACEDOWN; g->fd_since = 0; }
    } else { g->fd_since = 0; }
    if (g->facedown && g->lp[2] > -0.2f) {
        if (!g->fu_since) { g->fu_since = ms; }
        if (ms - g->fu_since > 200) { g->facedown = false; ev |= G_FACEUP; g->fu_since = 0; }
    } else { g->fu_since = 0; }

    g->tilt_x = atan2f(g->lp[0], fabsf(g->lp[2]) + 0.15f) * RAD2DEG;
    g->tilt_y = atan2f(g->lp[1], fabsf(g->lp[2]) + 0.15f) * RAD2DEG;

    /* turning the board over is not a tap */
    if (g->facedown || g->fd_since || g->fu_since) { ev &= ~(G_TAP | G_SHAKE); g->spike_t = 0; }
    return ev;
}

/* ------------------------------------------------------------------ radar trajectory */
void traj_gest_init(traj_gest_t *g) { memset(g, 0, sizeof *g); }

#define IDX(k) ((g->head - 1 - (k) + 2 * TRAJ_N) % TRAJ_N)   /* k = 0 is the newest sample */

uint32_t traj_gest_step(traj_gest_t *g, uint32_t ms, bool present, float x, float y, float r)
{
    if (!present) {
        if (ms - g->last_t > 200) { g->n = 0; }
        return 0;
    }
    g->last_t = ms;
    g->h[g->head].t = ms; g->h[g->head].x = x; g->h[g->head].y = y; g->h[g->head].r = r;
    g->head = (g->head + 1) % TRAJ_N;
    if (g->n < TRAJ_N) { g->n++; }
    if (ms < g->block || g->n < 4) { return 0; }

    uint32_t ev = 0;

    /* circle: accumulated turning of the velocity vector over the last 1.4 s */
    float turn = 0.0f, path = 0.0f, prev_ang = 0.0f;
    bool have_prev = false;
    int oldest = 0;
    while (oldest + 1 < g->n && ms - g->h[IDX(oldest + 1)].t <= 1400) { oldest++; }
    int anchor = oldest;
    for (int k = oldest - 1; k >= 0; k--) {
        float dx = g->h[IDX(k)].x - g->h[IDX(anchor)].x, dy = g->h[IDX(k)].y - g->h[IDX(anchor)].y;
        float d = sqrtf(dx * dx + dy * dy);
        if (d < 0.07f) { continue; }        /* ignore jitter: wait for a real step */
        float ang = atan2f(dy, dx);
        if (have_prev) {
            float da = ang - prev_ang;
            while (da > 3.14159265f)  { da -= 6.2831853f; }
            while (da < -3.14159265f) { da += 6.2831853f; }
            if (fabsf(da) > 2.0f) { turn = 0.0f; path = 0.0f; }   /* reversal: not a circle */
            else { turn += da; }
        }
        path += d;
        prev_ang = ang;
        have_prev = true;
        anchor = k;
    }
    if (fabsf(turn) > 4.6f && path > 1.4f) { ev = turn > 0 ? G_CIRCLE_CC : G_CIRCLE_CW; }

    /* swipe / push / pull: straight net displacement within the last 330 ms */
    if (!ev) {
        int k = 0;
        while (k + 1 < g->n && ms - g->h[IDX(k + 1)].t <= 330) { k++; }
        float dx = x - g->h[IDX(k)].x, dy = y - g->h[IDX(k)].y, dr = r - g->h[IDX(k)].r;
        float straight = 0.0f;
        for (int i = 0; i < k; i++) {
            float ex = g->h[IDX(i)].x - g->h[IDX(i + 1)].x, ey = g->h[IDX(i)].y - g->h[IDX(i + 1)].y;
            straight += sqrtf(ex * ex + ey * ey);
        }
        float net = sqrtf(dx * dx + dy * dy);
        bool direct = straight < net * 1.12f;    /* an arc is longer than its chord */
        if (direct && fabsf(dx) > 0.65f && fabsf(dx) > 1.8f * fabsf(dy)) { ev = dx > 0 ? G_SWIPE_R : G_SWIPE_L; }
        else if (direct && fabsf(dy) > 0.65f && fabsf(dy) > 1.8f * fabsf(dx)) { ev = dy > 0 ? G_SWIPE_U : G_SWIPE_D; }
        else if (fabsf(dr) > 0.12f && net < 0.35f) { ev = dr < 0 ? G_PUSH : G_PULL; }
    }

    if (ev) {
        g->block = ms + 800;
        g->n = 0;
    }
    return ev;
}

/* ------------------------------------------------------------------ breath: humidity rises fast */
uint32_t breath_step(breath_t *b, uint32_t ms, float rh)
{
    if (!b->init) { b->base = rh; b->init = true; }
    float rise = rh - b->base;
    uint32_t ev = 0;
    b->base += (rise > 0 ? 0.03f : 0.2f) * rise;
    if (!b->active && rise > 3.0f && ms - b->last > 2000) { b->active = true; b->last = ms; ev = G_BREATH; }
    if (b->active && rise < 1.0f) { b->active = false; }
    float s = rise / 12.0f;
    b->strength = s < 0 ? 0 : (s > 1 ? 1 : s);
    return ev;
}

/* ------------------------------------------------------------------ clap: sudden jump over the floor */
void clap_init(clap_t *c) { memset(c, 0, sizeof *c); }

uint32_t clap_step(clap_t *c, uint32_t ms, float db)
{
    if (!c->init) { c->floor_db = db; c->prev_db = db; c->init = true; }
    uint32_t ev = 0;
    if (db > -28.0f && db - c->floor_db > 20.0f && db - c->prev_db > 12.0f && ms >= c->block) {
        ev = G_CLAP;
        c->block = ms + 180;
    }
    c->floor_db += (db > c->floor_db ? 0.02f : 0.1f) * (db - c->floor_db);
    c->prev_db = db;
    return ev;
}
