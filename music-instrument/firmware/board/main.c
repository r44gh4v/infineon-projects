/*******************************************************************************
 * TESSERA on the PSOC Edge E84 AI kit (CM33 non-secure, bare metal).
 * Sensors -> core/app.c -> display + one-JSON-line messages on the KitProg3 UART
 * at 1,000,000 baud. Text commands come back the same way (type "help").
 ******************************************************************************/
#include "cybsp.h"
#include "retarget_io_init.h"
#include "app.h"
#include "display.h"
#include "link.h"
#include "mag.h"
#include "mic.h"
#include "radar_hw.h"
#include "sensors.h"
#include "speaker.h"
#include "tft_spi.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define printf link_printf               /* everything below prints without waiting */
#define CM55_BOOT_WAIT_TIME_USEC  (10U)
#define CM55_APP_BOOT_ADDR        (CYMEM_CM33_0_m55_nvm_START + CYBSP_MCUBOOT_HEADER_SIZE)
#define LINK_BAUD                 (1000000U)
#define LCD_HZ                    (50000000U)     /* "lcd test" checks it on the real wires */
#define FRAME_MS                  (16U)

static volatile uint32_t g_ms;
void SysTick_Handler(void) { g_ms++; link_tick(); }
uint32_t millis(void) { return g_ms; }

extern uint32_t radar_dma_cause;
static radar_dsp_t dsp;
static uint16_t    radar_frame[RD_FRAME];
static bool        mic_ok, send_sample;
static uint32_t    sample_pos, loop_max_us, frames_drawn, dsp_us, render_us, render_max_us, fps, xfer_max_us;
static uint32_t    wobble_end;
static float       gy_ab, gy_bb;         /* does the gyro predict what gravity does? 1.0 = yes */

/* ---------------------------------------------------------------- platform */
static bool laptop_on;           /* the web page plays the sound; the board's own speaker is speaker.on */

void plat_send(const char *line) { link_printf("%s\n", line); speaker_send(line); }

static void out_status(void)
{
    printf("{\"e\":\"out\",\"speaker\":%d,\"found\":%d,\"vol\":%d,\"laptop\":%d}\n", speaker.on, speaker.ok, speaker.volume, laptop_on);
}

void plat_record(void)
{
    if (!mic_ok) { app_sample_ready(false); return; }
    send_sample = false;
    mic_record_start();
}

static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/* One chunk of the recording per call, so sensors keep running while it streams. */
static void sample_pump(void)
{
    if (mic_record_done()) { send_sample = true; sample_pos = 0; speaker_sample(mic_record_data(), MIC_REC_LEN); }
    if (!send_sample || link_free() < 1500u) { return; }
    const uint8_t *p = mic_record_data() + sample_pos;
    uint32_t left = MIC_REC_LEN - sample_pos, n = left > 240u ? 240u : left;
    char out[340];
    uint32_t o = 0;
    for (uint32_t i = 0; i < n; i += 3) {
        uint32_t v = (uint32_t)p[i] << 16 | (i + 1 < n ? (uint32_t)p[i + 1] << 8 : 0u) | (i + 2 < n ? p[i + 2] : 0u);
        out[o++] = B64[v >> 18]; out[o++] = B64[(v >> 12) & 63];
        out[o++] = i + 1 < n ? B64[(v >> 6) & 63] : '=';
        out[o++] = i + 2 < n ? B64[v & 63] : '=';
    }
    out[o] = 0;
    printf("{\"e\":\"smp\",\"o\":%lu,\"n\":%lu,\"d\":\"%s\"}\n", (unsigned long)sample_pos, (unsigned long)MIC_REC_LEN, out);
    sample_pos += n;
    if (sample_pos >= MIC_REC_LEN) { send_sample = false; app_sample_ready(true); }
}

/* ---------------------------------------------------------------- LEDs and button */
static void leds_apply(void)
{
    bool rgb[3], l1, l2;
    app_leds(rgb, &l1, &l2);
    Cy_GPIO_Write(CYBSP_LED_RGB_RED_PORT,   CYBSP_LED_RGB_RED_PIN,   rgb[0] ? CYBSP_LED_STATE_ON : CYBSP_LED_STATE_OFF);
    Cy_GPIO_Write(CYBSP_LED_RGB_GREEN_PORT, CYBSP_LED_RGB_GREEN_PIN, rgb[1] ? CYBSP_LED_STATE_ON : CYBSP_LED_STATE_OFF);
    Cy_GPIO_Write(CYBSP_LED_RGB_BLUE_PORT,  CYBSP_LED_RGB_BLUE_PIN,  rgb[2] ? CYBSP_LED_STATE_ON : CYBSP_LED_STATE_OFF);
    Cy_GPIO_Write(CYBSP_USER_LED1_PORT, CYBSP_USER_LED1_PIN, l1 ? CYBSP_LED_STATE_ON : CYBSP_LED_STATE_OFF);
    Cy_GPIO_Write(CYBSP_USER_LED2_PORT, CYBSP_USER_LED2_PIN, l2 ? CYBSP_LED_STATE_ON : CYBSP_LED_STATE_OFF);
}

/* ---------------------------------------------------------------- commands */
static void screenshot(void)      /* run-length encoded rows: debugging the picture without a camera */
{
    for (int y = 0; y < APP_H; y++) {
        const uint16_t *row = &display_fb[y * APP_W];
        while (link_free() < 200u) { }
        printf("{\"e\":\"shot\",\"y\":%d,\"d\":\"", y);
        for (int x = 0; x < APP_W;) {
            int n = 1;
            while (x + n < APP_W && row[x + n] == row[x]) { n++; }
            while (link_free() < 200u) { }
            printf("%d:%x,", n, row[x]);
            x += n;
        }
        printf("\"}\n");
    }
}

/* Random pixels out at full speed, then slowly back: 4 rows as raw bits, the laptop compares them. */
static void lcd_test(void)
{
    static uint8_t raw[960];
    uint32_t r = 0x1234567u;
    for (uint32_t i = 0; i < 320u * 240u; i++) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; display_fb[i] = (uint16_t)r; }
    display_invalidate();
    display_commit();
    while (display_busy()) { }
    for (uint16_t y = 0; y < 240; y = (uint16_t)(y + 60)) {
        tft_read_gram_bb(0, y, 320, 1, raw, sizeof raw);
        while (link_free() < 3800u) { }
        printf("{\"e\":\"gram\",\"y\":%u,\"d\":\"", y);
        for (uint32_t i = 0; i < sizeof raw; i++) { printf("%02x", raw[i]); }
        printf("\"}\n");
        while (link_free() < 3800u) { }
        printf("{\"e\":\"fb\",\"y\":%u,\"d\":\"", y);
        for (uint32_t i = 0; i < 320; i++) { printf("%04x", display_fb[y * 320u + i]); }
        printf("\"}\n");
    }
}

static void platform_command(int argc, char **argv)
{
    const char *c = argv[0];
    if (!strcmp(c, "help")) {
        plat_send("{\"e\":\"log\",\"m\":\"scene <0-4|name|next> | pack <name|next> | scale next | root <0-11> | bpm <n> | mute | recenter | "
                  "flip <tx|ty|tswap|rx|ry|rswap> | inject <tap|shake|clap|swipel|swiper|push|pull|cw|breath> | rec | clear | "
                  "speaker <on|off|test> | laptop <on|off> | vol <0-100> | spk | wobble <seconds> | radar <on|off|thr n|min n> | lcd <mhz n|rate 39/50/60|test> | mag cal <start|stop> | stat | shot | st\"}");
    } else if (!strcmp(c, "stat")) {
        const mag_status_t *m = mag_status();
        printf("{\"e\":\"stat\",\"ver\":\"%s\",\"up\":%lu,\"imu\":%d,\"dps\":%d,\"sht\":%d,\"mag\":%d,\"mic\":%d,\"radar\":%d,"
               "\"radar_frames\":%lu,\"radar_err\":%lu,\"radar_rec\":%lu,\"radar_read_us\":%lu,\"dsp_us\":%lu,"
               "\"i2c_err\":%lu,\"drawn\":%lu,\"fps\":%lu,\"render_us\":%lu,\"render_max\":%lu,\"xfer_us\":%lu,\"xfer_max\":%lu,\"lcd_hz\":%lu,\"rdma\":\"%08lx\",\"gyro\":%.2f,\"dropped\":%lu,\"loop_max_us\":%lu,\"snr_thr\":%.1f,\"min_mag\":%.1f}\n",
               APP_VERSION, (unsigned long)millis(), sensors.imu, sensors.dps, sensors.sht, m->ok, mic_ok, radar_hw.ok,
               (unsigned long)radar_hw.frames, (unsigned long)radar_hw.errors, (unsigned long)radar_hw.recoveries,
               (unsigned long)radar_hw.read_us, (unsigned long)dsp_us, (unsigned long)sensors.errors,
               (unsigned long)frames_drawn, (unsigned long)fps, (unsigned long)render_us, (unsigned long)render_max_us,
               (unsigned long)display_stat.xfer_us, (unsigned long)xfer_max_us, (unsigned long)tft_get_state()->spi_hz,
               (unsigned long)radar_dma_cause,                gy_bb > 1e-4f ? (double)(gy_ab / gy_bb) : 0.0, (unsigned long)link_dropped, (unsigned long)loop_max_us,
               (double)dsp.snr_thr, (double)dsp.min_mag);
        loop_max_us = render_max_us = xfer_max_us = 0;
        gy_ab = gy_bb = 0;
    } else if (!strcmp(c, "speaker") && argc == 2) {
        if (!strcmp(argv[1], "test")) { speaker_send("{\"e\":\"tone\",\"f\":1000,\"d\":1.0}"); }
        else {
            speaker_on(!strcmp(argv[1], "on"));
            if (speaker.on) { speaker_send("{\"e\":\"ui\",\"k\":\"toggle\",\"v\":1}"); }     /* hear that it works */
        }
        out_status();
    } else if (!strcmp(c, "laptop") && argc == 2) {
        laptop_on = !strcmp(argv[1], "on");
        out_status();
    } else if (!strcmp(c, "vol") && argc == 2) {
        speaker_volume(atoi(argv[1]));
        out_status();
    } else if (!strcmp(c, "spk")) {
        char b[320];
        (void)speaker_status(b, sizeof b);
        printf("%s\n", b);
    } else if (!strcmp(c, "shot")) {
        screenshot();
    } else if (!strcmp(c, "radar") && argc >= 2) {
        if (!strcmp(argv[1], "on")) { radar_dsp_init(&dsp); (void)radar_hw_start(); }
        else if (!strcmp(argv[1], "off")) { radar_hw_stop(); }
        else if (!strcmp(argv[1], "thr") && argc == 3) { dsp.snr_thr = strtof(argv[2], NULL); }
        else if (!strcmp(argv[1], "min") && argc == 3) { dsp.min_mag = strtof(argv[2], NULL); }
        printf("{\"e\":\"log\",\"m\":\"radar %s thr %.1f min %.1f\"}\n", radar_hw.ok ? "on" : "off", (double)dsp.snr_thr, (double)dsp.min_mag);
    } else if (!strcmp(c, "mag") && argc == 3 && !strcmp(argv[1], "cal")) {
        float span[3] = { 0 };
        bool good = !strcmp(argv[2], "start") ? mag_cal_start(millis()) : mag_cal_stop(span);
        printf("{\"e\":\"log\",\"m\":\"mag cal %s: %s\"}\n", argv[2], good ? "ok" : "not enough movement");
    } else if (!strcmp(c, "lcd") && argc >= 2) {
        while (display_busy()) { }
        if (!strcmp(argv[1], "mhz") && argc == 3) {
            (void)tft_set_spi_hz((uint32_t)atoi(argv[2]) * 1000000u);
        } else if (!strcmp(argv[1], "rate") && argc == 3) {      /* panel refresh: 39, 60 ... (FRCTRL2) */
            uint8_t v = !strcmp(argv[2], "39") ? 0x1Fu : !strcmp(argv[2], "50") ? 0x15u : 0x0Fu;
            tft_cmd(0xC6, &v, 1);
        } else if (!strcmp(argv[1], "test")) {
            lcd_test();
        }
        display_invalidate();
        printf("{\"e\":\"log\",\"m\":\"lcd %lu Hz\"}\n", (unsigned long)tft_get_state()->spi_hz);
    } else if (!strcmp(c, "wobble")) {
        wobble_end = millis() + (argc > 1 ? (uint32_t)atoi(argv[1]) : 5u) * 1000u;
    } else if (!strcmp(c, "ping")) {
        printf("{\"e\":\"pong\",\"t\":%lu}\n", (unsigned long)millis());
    } else {
        plat_send("{\"e\":\"log\",\"m\":\"unknown command (try help)\"}");
    }
}

static void serial_poll(void)
{
    static char line[96];
    static size_t n;
    static bool bad;
    uint32_t err = Cy_SCB_UART_GetRxFifoStatus(CYBSP_DEBUG_UART_HW) & (CY_SCB_UART_RX_ERR_FRAME | CY_SCB_UART_RX_OVERFLOW);
    if (err) { Cy_SCB_UART_ClearRxFifoStatus(CYBSP_DEBUG_UART_HW, err); bad = true; }
    while (Cy_SCB_UART_GetNumInRxFifo(CYBSP_DEBUG_UART_HW) > 0) {
        char ch = (char)Cy_SCB_UART_Get(CYBSP_DEBUG_UART_HW);
        if (ch == '\r' || ch == '\n') {
            if (n && !bad) {
                line[n] = 0;
                char *argv[4];
                int argc = 0;
                for (char *t = strtok(line, " \t"); t && argc < 4; t = strtok(NULL, " \t")) { argv[argc++] = t; }
                bool status = argc && !strcmp(argv[0], "st");
                if (argc && !app_command(argc, argv)) { platform_command(argc, argv); }
                if (status) { out_status(); }
            }
            n = 0;
            bad = false;
        } else if (n < sizeof line - 1 && ch >= 0x20) {
            line[n++] = ch;
        }
    }
}

/* ---------------------------------------------------------------- main */
int main(void)
{
    if (CY_RSLT_SUCCESS != cybsp_init()) { handle_app_error(); }
    __enable_irq();
    init_retarget_io();
    SysTick_Config(SystemCoreClock / 1000u);
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    (void)debug_uart_apply(LINK_BAUD, NULL);
    speaker_boot();
    Cy_SysEnableCM55(MXCM55, CM55_APP_BOOT_ADDR, CM55_BOOT_WAIT_TIME_USEC);

    bool lcd_ok = display_init(LCD_HZ);
    uint32_t t_show = millis();
    app_init(millis());
    app_render(display_fb, millis());
    display_commit();
    while (display_busy() && millis() - t_show < 200u) { }
    if (!lcd_ok || display_busy()) { printf("{\"e\":\"log\",\"m\":\"display DMA failed\"}\n"); }

    sensors_init();
    if (speaker_init()) { speaker_on(true); }
    mic_ok = mic_init();
    (void)mag_init();
    radar_dsp_init(&dsp);
    (void)radar_hw_start();

    printf("\n{\"e\":\"hello\",\"fw\":\"tessera\",\"ver\":\"%s\",\"imu\":%d,\"dps\":%d,\"sht\":%d,\"mag\":%d,\"mic\":%d,\"radar\":%d}\n",
           APP_VERSION, sensors.imu, sensors.dps, sensors.sht, mag_status()->ok, mic_ok, radar_hw.ok);
    app_status();
    out_status();

    static app_in_t in;
    uint32_t t_imu = 0, t_mag = 0, t_frame = 0, t_tel = 0, t_baro = 0, last_cyc = DWT->CYCCNT;
    float acc[3] = { 0, 0, 1 }, gyr[3] = { 0 }, baro_pa = 0, p0 = 0;

    for (;;)
    {
        uint32_t cyc = DWT->CYCCNT, us = (cyc - last_cyc) / (SystemCoreClock / 1000000u);
        last_cyc = cyc;
        if (us > loop_max_us) { loop_max_us = us; }

        serial_poll();
        sample_pump();
        speaker_tick();

        uint32_t now = millis();
        in.ms = now;
        in.imu_new = in.env_new = in.radar_new = in.mic_new = false;
        in.alt_ok = in.heading_ok = false;

        if (now - t_imu >= 5u) {
            t_imu = now;
            float old[3] = { acc[0], acc[1], acc[2] };
            if (imu_read(acc, gyr)) {
                in.imu_new = true;
                if (wobble_end > now) {              /* self-test: pretend somebody rolls the board around */
                    float ph = (float)now * 0.004f, tx = 0.45f * sinf(ph), ty = 0.35f * cosf(ph * 0.7f);
                    acc[0] = sinf(tx); acc[1] = sinf(ty); acc[2] = sqrtf(1.0f - acc[0] * acc[0] - acc[1] * acc[1]);
                    gyr[0] = gyr[1] = gyr[2] = 0.0f;
                }
                memcpy(in.acc, acc, sizeof acc);
                memcpy(in.gyr, gyr, sizeof gyr);
                for (int i = 0; i < 3; i++) {
                    int j = (i + 1) % 3, k = (i + 2) % 3;
                    float p = (acc[j] * gyr[k] - acc[k] * gyr[j]) * 0.005f / 57.3f;
                    gy_ab += p * (acc[i] - old[i]);
                    gy_bb += p * p;
                }
            }
        }
        if (now - t_baro >= 10u && (t_baro = now, baro_read(&baro_pa))) {
            if (p0 == 0.0f) { p0 = baro_pa; }
            in.alt_ok = true;
            in.alt_m = (p0 - baro_pa) / 11.9f;               /* ~11.9 Pa per metre near sea level */
        }
        float t, rh;
        if (sht_poll(&t, &rh)) { in.env_new = true; in.temp_c = t; in.rh = rh; }
        if (now - t_mag >= 50u && mag_status()->ok) {
            t_mag = now;
            float m[3], temp, heading;
            bool tilt_ok;
            float a_ms2[3] = { acc[0] * 9.80665f, acc[1] * 9.80665f, acc[2] * 9.80665f };
            if (mag_read(m, &temp) && mag_heading(m, a_ms2, &heading, &tilt_ok)) { in.heading_ok = true; in.heading = heading; }
        }
        mag_poll(now);
        float db, bands[APP_BANDS];
        if (mic_ok && mic_poll(&db, bands)) { in.mic_new = true; in.mic_db = db; memcpy(in.band, bands, sizeof bands); }
        static uint32_t dsp_cyc;
        if (!radar_dsp_busy() && radar_hw_poll(radar_frame)) { radar_dsp_begin(radar_frame); dsp_cyc = 0; }
        if (radar_dsp_busy()) {                      /* a little radar maths per loop, never the whole frame */
            uint32_t c0 = DWT->CYCCNT, lim = 250u * (SystemCoreClock / 1000000u);
            do { in.radar_new = radar_dsp_slice(&dsp, &in.radar); } while (radar_dsp_busy() && DWT->CYCCNT - c0 < lim);
            dsp_cyc += DWT->CYCCNT - c0;
            if (in.radar_new) { dsp_us = dsp_cyc / (SystemCoreClock / 1000000u); in.radar_motion = dsp.motion; }
        }
        in.btn = Cy_GPIO_Read(CYBSP_USER_BTN_PORT, CYBSP_USER_BTN_PIN) == CYBSP_BTN_PRESSED;

        app_step(&in);
        leds_apply();

        if (now - t_tel >= 100u) {       /* raw values for the laptop's sensor panel */
            t_tel = now;
            printf("{\"e\":\"s\",\"acc\":[%.2f,%.2f,%.2f],\"mic\":%.0f,\"alt\":%.2f,\"radar\":{\"p\":%d,\"r\":%.2f,\"az\":%.2f,\"el\":%.2f,\"snr\":%.0f,\"mag\":%.0f}}\n",
                   (double)acc[0], (double)acc[1], (double)acc[2], (double)db, (double)in.alt_m,
                   in.radar.present, (double)in.radar.range_m, (double)in.radar.az, (double)in.radar.el,
                   (double)in.radar.snr, (double)in.radar.mag);
        }

        if (!display_busy() && now - t_frame >= FRAME_MS) {
            static uint32_t t_fps, n_fps;
            t_frame = now;
            if (display_stat.xfer_us > xfer_max_us) { xfer_max_us = display_stat.xfer_us; }
            uint32_t c0 = DWT->CYCCNT;
            app_render(display_fb, now);
            display_commit();
            render_us = (DWT->CYCCNT - c0) / (SystemCoreClock / 1000000u);
            if (render_us > render_max_us) { render_max_us = render_us; }
            frames_drawn++;
            n_fps++;
            if (now - t_fps >= 1000u) { fps = n_fps * 1000u / (now - t_fps); t_fps = now; n_fps = 0; }
        }
    }
}
