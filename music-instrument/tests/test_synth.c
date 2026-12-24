/* Renders every sound of the board synth to WAV and checks level, silence and stability. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "synth.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static int16_t wav[SYNTH_RATE * 40];
static int     wn;

static float run(float sec, float *peak)            /* returns RMS */
{
    int16_t b[SYNTH_BLOCK];
    double e = 0;
    int n = (int)(sec * SYNTH_RATE / SYNTH_BLOCK);
    *peak = 0;
    for (int k = 0; k < n; k++) {
        synth_render(b);
        for (int i = 0; i < SYNTH_BLOCK; i++) {
            float x = b[i] / 32768.0f;
            e += x * x;
            if (fabsf(x) > *peak) { *peak = fabsf(x); }
            if (wn < (int)(sizeof wav / 2)) { wav[wn++] = b[i]; }
        }
    }
    return (float)sqrt(e / (n * SYNTH_BLOCK));
}
static void save(const char *name)
{
    FILE *f = fopen(name, "wb");
    if (!f) { exit(1); }
    uint32_t h[11] = { 0x46464952, 36u + 2u * (uint32_t)wn, 0x45564157, 0x20746D66, 16, 0x00010001, SYNTH_RATE, SYNTH_RATE * 2, 0x00100002, 0x61746164, 2u * (uint32_t)wn };
    fwrite(h, 4, 11, f);
    fwrite(wav, 2, (size_t)wn, f);
    fclose(f);
    wn = 0;
}
static float freq_of(int from, int n)               /* zero crossings */
{
    int c = 0;
    for (int i = from + 1; i < from + n; i++) { c += (wav[i - 1] < 0) != (wav[i] < 0); }
    return (float)c * SYNTH_RATE / 2.0f / (float)n;
}

int main(void)
{
    static const char *const PACK[5] = { "tick", "chip", "glass", "tape", "wood" };
    static const char *const HITS[] = { "{\"e\":\"d\",\"k\":\"kick\",\"v\":0.90}", "{\"e\":\"d\",\"k\":\"snare\",\"v\":0.90}", "{\"e\":\"d\",\"k\":\"hat\",\"v\":0.90}",
        "{\"e\":\"d\",\"k\":\"clap\",\"v\":0.90}", "{\"e\":\"d\",\"k\":\"thud\",\"v\":0.90}", "{\"e\":\"d\",\"k\":\"swell\",\"v\":0.90}",
        "{\"e\":\"ui\",\"k\":\"tick\",\"v\":0.90}", "{\"e\":\"ui\",\"k\":\"toggle\",\"v\":0.90}", "{\"e\":\"ui\",\"k\":\"swoosh\",\"v\":0.90}", "{\"e\":\"ui\",\"k\":\"scene\",\"v\":0.90}" };
    float pk, rms;
    char s[200];
    synth_init();
    synth_volume(1, 1);
    rms = run(0.3f, &pk);
    CHECK(pk == 0, "silent before anything plays (%f)", (double)pk);
    wn = 0;
    synth_msg("{\"e\":\"tone\",\"f\":1000,\"d\":0.5}");
    run(0.5f, &pk);
    CHECK(fabsf(freq_of(12000, 9600) - 1000) < 8, "1 kHz tone is %f Hz", (double)freq_of(12000, 9600));
    for (int p = 0; p < 5; p++) {
        snprintf(s, sizeof s, "{\"e\":\"st\",\"scene\":0,\"name\":\"MOSAIC\",\"pack\":%d,\"scale\":0}", p);
        synth_msg(s);
        run(3.0f, &pk); wn = 0;
        for (int i = 0; i < 6; i++) {
            snprintf(s, sizeof s, "{\"e\":\"n\",\"i\":\"pluck\",\"m\":%d.00,\"v\":0.80,\"d\":0.22}", 48 + 7 * i);
            synth_msg(s);
            rms = run(0.3f, &pk);
            CHECK(pk > 0.12f && rms > 0.01f, "%s note %d too quiet: peak %.3f rms %.3f", PACK[p], 48 + 7 * i, (double)pk, (double)rms);
        }
        for (unsigned i = 0; i < sizeof HITS / sizeof HITS[0]; i++) {
            synth_msg(HITS[i]);
            run(i == 5 ? 2.0f : 0.35f, &pk);
            CHECK(pk > 0.04f, "%s %s too quiet: %.3f", PACK[p], HITS[i], (double)pk);
        }
        for (int i = 0; i < 30; i++) {
            snprintf(s, sizeof s, "{\"e\":\"air\",\"on\":1,\"m\":%.2f,\"c\":%.2f,\"a\":0.80,\"r\":0.40}", 55 + i * 0.4, i / 30.0);
            synth_msg(s);
            rms = run(0.04f, &pk);
        }
        CHECK(pk > 0.08f && pk <= 1, "%s air level %.3f", PACK[p], (double)pk);
        for (int i = 0; i < 8; i++) { synth_msg("{\"e\":\"pad\",\"m\":[48,55,60,64],\"c\":0.50,\"a\":0.60,\"s\":0.30}"); rms = run(0.2f, &pk); }
        CHECK(pk > 0.03f, "%s pad level %.3f", PACK[p], (double)pk);
        synth_msg("{\"e\":\"off\"}");
        run(0.5f, &pk);
        snprintf(s, sizeof s, "tests/build/synth_%s.wav", PACK[p]);
        save(s);
        run(7.0f, &pk);
        rms = run(0.5f, &pk);
        CHECK(pk < 0.002f, "%s must fade to silence, still %.4f", PACK[p], (double)pk);
        CHECK(synth_voices() == 0, "%d voices stuck", synth_voices());
    }
    for (int i = 0; i < 200; i++) {                 /* shaking wildly: more notes than voices */
        snprintf(s, sizeof s, "{\"e\":\"n\",\"i\":\"pluck\",\"m\":%d.00,\"v\":1.00,\"d\":0.80}", 40 + i % 50);
        synth_msg(s);
        run(0.01f, &pk);
        CHECK(pk <= 0.98f, "overload %.3f", (double)pk);
    }
    static uint8_t u[20000];
    for (int i = 0; i < 20000; i++) { u[i] = (uint8_t)((i / 20) % 2 ? 0x90 : 0x10); }     /* 400 Hz square */
    synth_sample(u, 20000);
    run(6.0f, &pk); wn = 0;
    synth_msg("{\"e\":\"n\",\"i\":\"sample\",\"m\":60.00,\"v\":0.80,\"d\":1.00}");
    rms = run(1.0f, &pk);
    CHECK(rms > 0.05f && fabsf(freq_of(9600, 19200) - 400) < 6, "sample plays at %.0f Hz, rms %.3f", (double)freq_of(9600, 19200), (double)rms);
    for (const char *const *j = (const char *const[]){ "", "{", "{\"e\":", "{\"e\":\"pad\",\"m\":[", "{\"e\":\"n\"", "{\"e\":\"d\"}", NULL }; *j; j++) { synth_msg(*j); }
    synth_volume(1, 0);
    run(0.3f, &pk);
    rms = run(0.1f, &pk);
    CHECK(pk == 0, "speaker off must be silent (%f)", (double)pk);
    printf("synth: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
