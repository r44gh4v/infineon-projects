/*******************************************************************************
 * e84-tft-lab: Interactive Multi-Mode Display Showcase on KIT_PSE84_AI (CM33)
 *
 * Wiring (J14 3.3 V header, hardware SCB10 SPI):
 *   SCK=P16_0  MOSI=P16_1  MISO=P16_2  CS=P16_3  DC=P16_4  RST=P16_6
 *
 * Controls:
 *   - Press SW1 (P7_0) to cycle scenes
 *   - UART @ 115200: '0'..'5' pick scene, 'b' SPI benchmark, 'r' rotate,
 *     'i' toggle invert, 'g' toggle RGB/BGR, 'a' toggle auto-cycle, 'h' help
 ******************************************************************************/
#include "cybsp.h"
#include "retarget_io_init.h"
#include "tft_spi.h"
#include "gfx2d.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define CM55_BOOT_WAIT_TIME_USEC  (10U)
#define CM55_APP_BOOT_ADDR        (CYMEM_CM33_0_m55_nvm_START + CYBSP_MCUBOOT_HEADER_SIZE)

#define FB_W 320U
#define FB_H 240U
#define M_PI_F 3.14159265f

/* Full 320x240 RGB565 framebuffer (150 KB) in 1 MB CM33 SRAM! */
static uint16_t g_fb[FB_W * FB_H] __attribute__((aligned(4)));
static gfx_canvas_t g_cv = { .fb = g_fb, .w = FB_W, .h = FB_H };

/* Simple DWT cycle counter for accurate microsecond timing */
static inline void dwt_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}
static inline uint32_t ms_now(void)
{
    return (uint32_t)(DWT->CYCCNT / (SystemCoreClock / 1000UL));
}

/* Onboard 1.8 V I2C helper (SCB0: SHT40=0x44, BMI270=0x68, DPS368=0x77) */
static cy_stc_scb_i2c_context_t g_i2c_ctx;

static void i2c_sensor_init(void)
{
    Cy_SCB_I2C_Init(CYBSP_I2C_CONTROLLER_HW, &CYBSP_I2C_CONTROLLER_config, &g_i2c_ctx);
    Cy_SCB_I2C_Enable(CYBSP_I2C_CONTROLLER_HW);
}

static bool i2c_write_bytes(uint8_t addr, const uint8_t *buf, size_t len)
{
    if (Cy_SCB_I2C_MasterSendStart(CYBSP_I2C_CONTROLLER_HW, addr, CY_SCB_I2C_WRITE_XFER, 20, &g_i2c_ctx) != CY_SCB_I2C_SUCCESS) {
        Cy_SCB_I2C_MasterSendStop(CYBSP_I2C_CONTROLLER_HW, 10, &g_i2c_ctx);
        return false;
    }
    for (size_t i = 0; i < len; i++) {
        if (Cy_SCB_I2C_MasterWriteByte(CYBSP_I2C_CONTROLLER_HW, buf[i], 20, &g_i2c_ctx) != CY_SCB_I2C_SUCCESS) {
            Cy_SCB_I2C_MasterSendStop(CYBSP_I2C_CONTROLLER_HW, 10, &g_i2c_ctx);
            return false;
        }
    }
    Cy_SCB_I2C_MasterSendStop(CYBSP_I2C_CONTROLLER_HW, 10, &g_i2c_ctx);
    return true;
}

static bool i2c_read_bytes(uint8_t addr, uint8_t *buf, size_t len)
{
    if (Cy_SCB_I2C_MasterSendStart(CYBSP_I2C_CONTROLLER_HW, addr, CY_SCB_I2C_READ_XFER, 20, &g_i2c_ctx) != CY_SCB_I2C_SUCCESS) {
        Cy_SCB_I2C_MasterSendStop(CYBSP_I2C_CONTROLLER_HW, 10, &g_i2c_ctx);
        return false;
    }
    for (size_t i = 0; i < len; i++) {
        cy_en_scb_i2c_command_t ack = (i + 1U < len) ? CY_SCB_I2C_ACK : CY_SCB_I2C_NAK;
        if (Cy_SCB_I2C_MasterReadByte(CYBSP_I2C_CONTROLLER_HW, ack, &buf[i], 20, &g_i2c_ctx) != CY_SCB_I2C_SUCCESS) {
            Cy_SCB_I2C_MasterSendStop(CYBSP_I2C_CONTROLLER_HW, 10, &g_i2c_ctx);
            return false;
        }
    }
    Cy_SCB_I2C_MasterSendStop(CYBSP_I2C_CONTROLLER_HW, 10, &g_i2c_ctx);
    return true;
}

static bool i2c_probe(uint8_t addr)
{
    cy_en_scb_i2c_status_t st = Cy_SCB_I2C_MasterSendStart(CYBSP_I2C_CONTROLLER_HW, addr, CY_SCB_I2C_WRITE_XFER, 10, &g_i2c_ctx);
    Cy_SCB_I2C_MasterSendStop(CYBSP_I2C_CONTROLLER_HW, 10, &g_i2c_ctx);
    return (st == CY_SCB_I2C_SUCCESS);
}

static bool read_sht40(float *temp_c, float *rh)
{
    uint8_t cmd = 0xFDU;
    uint8_t raw[6];
    if (!i2c_write_bytes(0x44U, &cmd, 1)) return false;
    Cy_SysLib_Delay(10);
    if (!i2c_read_bytes(0x44U, raw, 6)) return false;
    uint16_t tr = (uint16_t)((raw[0] << 8) | raw[1]);
    uint16_t hr = (uint16_t)((raw[3] << 8) | raw[4]);
    *temp_c = -45.0f + 175.0f * (float)tr / 65535.0f;
    float h = -6.0f + 125.0f * (float)hr / 65535.0f;
    if (h < 0.0f) h = 0.0f;
    if (h > 100.0f) h = 100.0f;
    *rh = h;
    return true;
}

static bool read_reg8(uint8_t addr, uint8_t reg, uint8_t *val)
{
    if (!i2c_write_bytes(addr, &reg, 1)) return false;
    return i2c_read_bytes(addr, val, 1);
}

/* ---------------------------------------------------------------------------
 * Benchmark full-screen RGB565 throughput at multiple SCB10 SPI clocks
 * --------------------------------------------------------------------------- */
static void run_spi_benchmark(void)
{
    static const uint32_t rates[] = { 10000000UL, 12500000UL, 16700000UL, 25000000UL };
    static const uint16_t colors[4] = { TFT_RED, TFT_GREEN, TFT_BLUE, TFT_BLACK };
    printf("\r\n=== SCB10 Hardware SPI Benchmark (320x240 RGB565 = 153600 B/frame) ===\r\n");
    for (size_t i = 0; i < 4; i++) {
        uint32_t actual = tft_set_spi_hz(rates[i]);
        uint32_t t0 = ms_now();
        for (int f = 0; f < 4; f++) {
            tft_fill(colors[f]);
        }
        uint32_t dt = ms_now() - t0;
        if (dt == 0U) dt = 1U;
        float fps = 4000.0f / (float)dt;
        float mbs = (4.0f * 153.6f) / (float)dt;
        printf("  REQ %2lu.%lu MHz -> ACT %5.2f MHz | 4 fill frames: %4lu ms | %5.2f FPS | %.2f MB/s\r\n",
               rates[i]/1000000UL, (rates[i]%1000000UL)/100000UL,
               (float)actual / 1e6f, dt, fps, mbs);

        /* Also measure full framebuffer blit (realistic game / LVGL full redraw) */
        t0 = ms_now();
        for (int f = 0; f < 4; f++) {
            tft_blit_rgb565_le(g_fb, 0, 0, FB_W, FB_H);
        }
        dt = ms_now() - t0;
        if (dt == 0U) dt = 1U;
        printf("     [full RAM blit LE->BE swap] %4lu ms | %5.2f FPS | %.2f MB/s\r\n",
               dt, 4000.0f / (float)dt, (4.0f * 153.6f) / (float)dt);
    }
    tft_set_spi_hz(25000000UL);
    printf("======================================================================\r\n\r\n");
}

/* ---------------------------------------------------------------------------
 * Scene 0: Color / Orientation / Controller Diagnostic
 * --------------------------------------------------------------------------- */
static void render_diag(uint32_t fps_x10)
{
    const tft_state_t *st = tft_get_state();
    gfx_clear(&g_cv, TFT_BLACK);

    char hdr[48];
    snprintf(hdr, sizeof(hdr), "%s ID:%02X%02X%02X", tft_driver_name(st->driver), st->id[0], st->id[1], st->id[2]);
    gfx_fill_rect(&g_cv, 0, 0, FB_W, 30, TFT_DKGRAY);
    gfx_draw_text(&g_cv, 8, 8, hdr, TFT_CYAN, TFT_DKGRAY, 2, false);

    static const struct { const char *lbl; uint16_t col; } bars[8] = {
        {"RED", TFT_RED}, {"GRN", TFT_GREEN}, {"BLU", TFT_BLUE}, {"WHT", TFT_WHITE},
        {"CYN", TFT_CYAN}, {"MAG", TFT_MAGENTA}, {"YEL", TFT_YELLOW}, {"BLK", TFT_BLACK}
    };
    for (int i = 0; i < 8; i++) {
        gfx_fill_rect(&g_cv, i * 40, 34, 40, 108, bars[i].col);
        gfx_draw_text(&g_cv, i * 40 + 4, 148, bars[i].lbl,
                      (bars[i].col == TFT_BLACK) ? TFT_WHITE : bars[i].col, TFT_BLACK, 2, false);
    }

    for (int x = 0; x < (int)FB_W; x++) {
        uint8_t h = (uint8_t)((x * 255) / (FB_W - 1));
        gfx_vline(&g_cv, x, 170, 26, gfx_hsv565(h, 255, 255));
    }

    char foot[64];
    snprintf(foot, sizeof(foot), "INV:%d BGR:%d %.1fMHz %lu.%luFPS",
             st->invert ? 1 : 0, st->bgr ? 1 : 0, (float)st->spi_hz / 1e6f,
             fps_x10 / 10UL, fps_x10 % 10UL);
    gfx_draw_text(&g_cv, 6, 208, foot, TFT_WHITE, TFT_BLACK, 1, false);
    gfx_draw_text(&g_cv, 6, 222, "SW1: NEXT SCENE | UART: h=HELP", TFT_GRAY, TFT_BLACK, 1, false);

    gfx_rect(&g_cv, 0, 0, FB_W, FB_H, TFT_WHITE);
    gfx_fill_rect(&g_cv, 0, 0, 10, 10, TFT_RED);
    gfx_fill_rect(&g_cv, FB_W - 10, 0, 10, 10, TFT_GREEN);
    gfx_fill_rect(&g_cv, 0, FB_H - 10, 10, 10, TFT_BLUE);
    gfx_fill_rect(&g_cv, FB_W - 10, FB_H - 10, 10, 10, TFT_YELLOW);
}

/* ---------------------------------------------------------------------------
 * Scene 1: Synth / Music Instrument Visualizer (24-band EQ + dual wave + BPM)
 * --------------------------------------------------------------------------- */
static void render_synth(float t, uint32_t fps_x10)
{
    gfx_clear(&g_cv, gfx_rgb565(6, 8, 18));

    /* Subtle grid */
    for (int y = 40; y < 220; y += 30) gfx_hline(&g_cv, 0, y, FB_W, gfx_rgb565(20, 26, 48));
    for (int x = 0; x < (int)FB_W; x += 32) gfx_vline(&g_cv, x, 30, 190, gfx_rgb565(20, 26, 48));

    gfx_fill_rect(&g_cv, 0, 0, FB_W, 28, gfx_rgb565(16, 22, 42));
    gfx_draw_text(&g_cv, 8, 7, "PULSE SYNTH", TFT_CYAN, 0, 2, false);

    /* Pulsing BPM indicator (120 BPM) */
    float beat = fmodf(t * 2.0f, 1.0f);
    uint8_t br = (uint8_t)(255.0f * (1.0f - beat));
    gfx_fill_circle(&g_cv, 294, 14, 7, gfx_rgb565(br, (uint8_t)(br / 3), 255));
    gfx_draw_text(&g_cv, 208, 10, "120 BPM", TFT_YELLOW, 0, 1, false);

    /* 20 spectrum bars with peak caps */
    static float peak[20];
    for (int i = 0; i < 20; i++) {
        float wv = 0.5f + 0.5f * sinf(t * 3.8f + i * 0.48f) * cosf(t * 1.4f - i * 0.22f);
        float h = 14.0f + 98.0f * wv;
        if (h > peak[i]) peak[i] = h;
        else peak[i] -= 1.6f;
        int x = 6 + i * 15;
        int bh = (int)h;
        uint16_t col = gfx_hsv565((uint8_t)(i * 11 + (int)(t * 40)), 255, 255);
        gfx_fill_rect(&g_cv, x, 218 - bh, 11, bh, col);
        gfx_fill_rect(&g_cv, x, 216 - (int)peak[i], 11, 2, TFT_WHITE);
    }

    /* Dual glowing oscilloscope ribbons */
    int py1 = 76, py2 = 76;
    for (int x = 0; x < (int)FB_W; x += 2) {
        int y1 = 74 + (int)(26.0f * sinf(t * 5.0f + x * 0.045f) * cosf(t * 1.7f + x * 0.012f));
        int y2 = 74 + (int)(20.0f * sinf(t * 3.4f - x * 0.062f));
        if (x > 0) {
            gfx_line(&g_cv, x - 2, py1, x, y1, TFT_CYAN);
            gfx_line(&g_cv, x - 2, py1 + 1, x, y1 + 1, TFT_WHITE);
            gfx_line(&g_cv, x - 2, py2, x, y2, TFT_MAGENTA);
        }
        py1 = y1;
        py2 = y2;
    }

    char info[48];
    snprintf(info, sizeof(info), "C-M33 200MHz  %lu.%lu FPS  SCB10 25MHz", fps_x10 / 10UL, fps_x10 % 10UL);
    gfx_draw_text(&g_cv, 8, 226, info, TFT_GRAY, 0, 1, false);
}

/* ---------------------------------------------------------------------------
 * Scene 2: True 3D Rotating Wireframe Cube + Color Rings
 * --------------------------------------------------------------------------- */
static void render_cube(float t, uint32_t fps_x10)
{
    gfx_clear(&g_cv, TFT_BLACK);

    /* Concentric radar-style rings */
    gfx_circle(&g_cv, 160, 124, 96, gfx_rgb565(0, 50, 70));
    gfx_circle(&g_cv, 160, 124, 64, gfx_rgb565(0, 70, 90));
    gfx_circle(&g_cv, 160, 124, 32, gfx_rgb565(0, 90, 110));

    static const float verts[8][3] = {
        {-1,-1,-1},{ 1,-1,-1},{ 1, 1,-1},{-1, 1,-1},
        {-1,-1, 1},{ 1,-1, 1},{ 1, 1, 1},{-1, 1, 1}
    };
    static const uint8_t edges[12][2] = {
        {0,1},{1,2},{2,3},{3,0},
        {4,5},{5,6},{6,7},{7,4},
        {0,4},{1,5},{2,6},{3,7}
    };

    float ax = t * 1.1f, ay = t * 1.6f, az = t * 0.7f;
    float cx = cosf(ax), sx = sinf(ax);
    float cy = cosf(ay), sy = sinf(ay);
    float cz = cosf(az), sz = sinf(az);

    int px[8], py[8];
    float pz[8];
    for (int i = 0; i < 8; i++) {
        float x = verts[i][0], y = verts[i][1], z = verts[i][2];
        /* Rotate X */
        float y1 = y * cx - z * sx;
        float z1 = y * sx + z * cx;
        /* Rotate Y */
        float x2 = x * cy + z1 * sy;
        float z2 = -x * sy + z1 * cy;
        /* Rotate Z */
        float x3 = x2 * cz - y1 * sz;
        float y3 = x2 * sz + y1 * cz;
        float d = 3.2f / (z2 + 4.4f);
        px[i] = 160 + (int)(x3 * 64.0f * d);
        py[i] = 124 + (int)(y3 * 64.0f * d);
        pz[i] = z2;
    }

    for (int e = 0; e < 12; e++) {
        int a = edges[e][0], b = edges[e][1];
        float depth = (pz[a] + pz[b]) * 0.5f;
        uint8_t bright = (uint8_t)(255.0f - (depth + 1.8f) * 45.0f);
        if (bright < 90U) bright = 90U;
        uint16_t col = gfx_hsv565((uint8_t)(e * 18 + (int)(t * 35)), 220, bright);
        gfx_line(&g_cv, px[a], py[a], px[b], py[b], col);
    }
    for (int i = 0; i < 8; i++) {
        gfx_fill_circle(&g_cv, px[i], py[i], 3, TFT_WHITE);
    }

    gfx_draw_text(&g_cv, 8, 8, "3D FULL-FB ENGINE", TFT_YELLOW, 0, 2, false);
    char fps[32];
    snprintf(fps, sizeof(fps), "%lu.%lu FPS  (150 KB RAM)", fps_x10 / 10UL, fps_x10 % 10UL);
    gfx_draw_text(&g_cv, 8, 224, fps, TFT_CYAN, 0, 1, false);
}

/* ---------------------------------------------------------------------------
 * Scene 3: Smooth Colorful Plasma Field (rendered at 2x2 pixel blocks for speed)
 * --------------------------------------------------------------------------- */
static void render_plasma(float t, uint32_t fps_x10)
{
    for (int y = 0; y < (int)FB_H; y += 4) {
        float fy = (float)y * 0.045f;
        for (int x = 0; x < (int)FB_W; x += 4) {
            float fx = (float)x * 0.042f;
            float v = sinf(fx + t * 1.8f) + sinf(fy - t * 1.3f)
                    + sinf((fx + fy) * 0.7f + t)
                    + sinf(sqrtf((fx - 6.7f) * (fx - 6.7f) + (fy - 5.4f) * (fy - 5.4f)) * 1.4f - t * 2.2f);
            uint8_t h = (uint8_t)((v * 0.125f + 0.5f) * 255.0f);
            uint16_t col = gfx_hsv565(h, 255, 255);
            gfx_fill_rect(&g_cv, x, y, 4, 4, col);
        }
    }
    gfx_fill_rect(&g_cv, 6, 6, 204, 24, TFT_BLACK);
    gfx_draw_text(&g_cv, 12, 11, "COLOR PLASMA", TFT_WHITE, TFT_BLACK, 2, false);
    char fps[24];
    snprintf(fps, sizeof(fps), "%lu.%lu FPS", fps_x10 / 10UL, fps_x10 % 10UL);
    gfx_fill_rect(&g_cv, 6, 218, 92, 16, TFT_BLACK);
    gfx_draw_text(&g_cv, 12, 222, fps, TFT_YELLOW, TFT_BLACK, 1, false);
}

/* ---------------------------------------------------------------------------
 * Scene 4: Retro Off-Grid Status Console / Terminal
 * --------------------------------------------------------------------------- */
static void render_console(uint32_t uptime_ms, uint32_t fps_x10, bool has_sht, bool has_bmi, bool has_dps)
{
    const tft_state_t *st = tft_get_state();
    gfx_clear(&g_cv, gfx_rgb565(0, 12, 8));
    gfx_fill_rect(&g_cv, 0, 0, FB_W, 24, gfx_rgb565(0, 90, 45));
    gfx_draw_text(&g_cv, 8, 5, "E84 STATUS CONSOLE", TFT_WHITE, 0, 2, false);

    char lines[11][42];
    snprintf(lines[0], sizeof(lines[0]), "[OK] MCU  : PSE846GPS2DBZC4A");
    snprintf(lines[1], sizeof(lines[1]), "[OK] CORE : CM33 %luMHz + CM55", SystemCoreClock / 1000000UL);
    snprintf(lines[2], sizeof(lines[2]), "[OK] DISP : %s %02X%02X%02X", tft_driver_name(st->driver), st->id[0], st->id[1], st->id[2]);
    snprintf(lines[3], sizeof(lines[3]), "[OK] BUS  : SCB10 %.2f MHz", (float)st->spi_hz / 1e6f);
    snprintf(lines[4], sizeof(lines[4]), "[OK] RES  : %ux%u ROT:%u INV:%d", st->width, st->height, st->rotation, st->invert);
    snprintf(lines[5], sizeof(lines[5]), "[OK] RAM  : 150KB FB IN CM33 SRAM");
    snprintf(lines[6], sizeof(lines[6]), "[%s] SHT40: 0x44 HUMIDITY/TEMP", has_sht ? "OK" : "--");
    snprintf(lines[7], sizeof(lines[7]), "[%s] BMI270: 0x68 6-AXIS IMU", has_bmi ? "OK" : "--");
    snprintf(lines[8], sizeof(lines[8]), "[%s] DPS368: 0x77 BAROMETER", has_dps ? "OK" : "--");
    snprintf(lines[9], sizeof(lines[9]), "[OK] UP   : %lu.%lu s | %lu.%lu FPS", uptime_ms/1000UL, (uptime_ms%1000UL)/100UL, fps_x10/10UL, fps_x10%10UL);
    snprintf(lines[10], sizeof(lines[10]), "> READY. PRESS SW1 FOR NEXT SCENE_");

    for (int i = 0; i < 11; i++) {
        uint16_t col = (i == 10) ? TFT_CYAN : (strstr(lines[i], "[OK]") ? gfx_rgb565(60, 255, 130) : TFT_ORANGE);
        gfx_draw_text(&g_cv, 8, 34 + i * 18, lines[i], col, 0, 1, false);
    }
}

/* ---------------------------------------------------------------------------
 * Scene 5: Live Onboard Sensor HUD (SHT40 + BMI270/DPS368 probes)
 * --------------------------------------------------------------------------- */
static void render_hud(float temp, float rh, bool sht_ok, uint8_t bmi_id, uint8_t dps_id)
{
    gfx_clear(&g_cv, gfx_rgb565(10, 12, 20));
    gfx_fill_rect(&g_cv, 0, 0, FB_W, 28, gfx_rgb565(28, 34, 56));
    gfx_draw_text(&g_cv, 8, 7, "LIVE SENSOR HUD", TFT_CYAN, 0, 2, false);

    char b[40];
    if (sht_ok) {
        snprintf(b, sizeof(b), "TEMP  %5.2f C", temp);
        gfx_draw_text(&g_cv, 12, 46, b, TFT_ORANGE, 0, 2, false);
        float ft = (temp - 15.0f) / 40.0f;
        if (ft < 0.0f) ft = 0.0f;
        if (ft > 1.0f) ft = 1.0f;
        gfx_fill_rect(&g_cv, 12, 72, 296, 18, TFT_DKGRAY);
        gfx_fill_rect(&g_cv, 12, 72, (int)(ft * 296.0f), 18, TFT_ORANGE);

        snprintf(b, sizeof(b), "RH    %5.1f %%", rh);
        gfx_draw_text(&g_cv, 12, 108, b, TFT_CYAN, 0, 2, false);
        float fr = rh / 100.0f;
        if (fr < 0.0f) fr = 0.0f;
        if (fr > 1.0f) fr = 1.0f;
        gfx_fill_rect(&g_cv, 12, 134, 296, 18, TFT_DKGRAY);
        gfx_fill_rect(&g_cv, 12, 134, (int)(fr * 296.0f), 18, TFT_CYAN);
    } else {
        gfx_draw_text(&g_cv, 12, 70, "SHT40 READ ERROR", TFT_RED, 0, 2, false);
    }

    snprintf(b, sizeof(b), "BMI270 ID: 0x%02X", bmi_id);
    gfx_draw_text(&g_cv, 12, 174, b, TFT_YELLOW, 0, 2, false);
    snprintf(b, sizeof(b), "DPS368 ID: 0x%02X", dps_id);
    gfx_draw_text(&g_cv, 12, 200, b, gfx_rgb565(120, 255, 160), 0, 2, false);
}

static void print_help(void)
{
    printf("Commands: 0=diag 1=synth 2=cube 3=plasma 4=console 5=hud\r\n"
           "          b=SPI bench  r=rotate  i=invert  g=RGB/BGR  a=auto-cycle  h=help\r\n");
}

int main(void)
{
    cy_rslt_t result = cybsp_init();
    if (result != CY_RSLT_SUCCESS) {
        handle_app_error();
    }
    __enable_irq();
    dwt_init();
    init_retarget_io();

    printf("\r\n=== KIT_PSE84_AI Display Lab (ModusToolbox C / SCB10) ===\r\n");

    /* Start CM55 idle cleanly */
    Cy_SysEnableCM55(MXCM55, CM55_APP_BOOT_ADDR, CM55_BOOT_WAIT_TIME_USEC);

    /* Ensure SW1 input with pull-up */
    Cy_GPIO_Pin_FastInit(CYBSP_USER_BTN_PORT, CYBSP_USER_BTN_PIN, CY_GPIO_DM_PULLUP, 1U, HSIOM_SEL_GPIO);

    /* Initialize TFT on SCB10 @ 25 MHz, landscape (320x240) */
    tft_init(25000000UL, 1U);
    const tft_state_t *st = tft_get_state();
    printf("Detected controller: %s  ID=%02X %02X %02X  SPI=%.2f MHz  INV=%d  BGR=%d\r\n",
           tft_driver_name(st->driver), st->id[0], st->id[1], st->id[2],
           (float)st->spi_hz / 1e6f, st->invert ? 1 : 0, st->bgr ? 1 : 0);

    /* Probe onboard 1.8 V sensors */
    i2c_sensor_init();
    bool has_sht = i2c_probe(0x44U);
    bool has_bmi = i2c_probe(0x68U);
    bool has_dps = i2c_probe(0x77U);
    uint8_t bmi_id = 0, dps_id = 0;
    if (has_bmi) read_reg8(0x68U, 0x00U, &bmi_id);
    if (has_dps) read_reg8(0x77U, 0x0DU, &dps_id);
    printf("I2C sensors: SHT40=%d BMI270=%d(0x%02X) DPS368=%d(0x%02X)\r\n",
           has_sht, has_bmi, bmi_id, has_dps, dps_id);

    /* Run real hardware SPI benchmark on boot */
    run_spi_benchmark();
    print_help();

    int scene = 0;
    bool auto_cycle = true;
    uint32_t last_switch = ms_now();
    uint32_t last_hud = 0;
    uint32_t fps_x10 = 190;
    float temp = 0.0f, rh = 0.0f;
    bool sht_ok = false;
    bool prev_btn = true;

    for (;;) {
        uint32_t t0 = ms_now();

        /* SW1 button edge detect (active LOW) */
        bool btn = (Cy_GPIO_Read(CYBSP_USER_BTN_PORT, CYBSP_USER_BTN_PIN) != 0U);
        if (!btn && prev_btn) {
            scene = (scene + 1) % 6;
            auto_cycle = false;
            last_switch = t0;
            printf("SW1 -> scene %d\r\n", scene);
            Cy_GPIO_Inv(CYBSP_USER_LED1_PORT, CYBSP_USER_LED1_PIN);
        }
        prev_btn = btn;

        /* Non-blocking UART command check */
        if (Cy_SCB_UART_GetNumInRxFifo(CYBSP_DEBUG_UART_HW) > 0U) {
            char ch = (char)Cy_SCB_ReadRxFifo(CYBSP_DEBUG_UART_HW);
            if (ch >= '0' && ch <= '5') {
                scene = ch - '0';
                auto_cycle = false;
                printf("Scene -> %d\r\n", scene);
            } else if (ch == 'b' || ch == 'B') {
                run_spi_benchmark();
            } else if (ch == 'r' || ch == 'R') {
                tft_set_rotation((uint8_t)((tft_get_state()->rotation + 1U) & 3U));
                printf("Rotation -> %u\r\n", tft_get_state()->rotation);
            } else if (ch == 'i' || ch == 'I') {
                tft_set_inversion(!tft_get_state()->invert);
                printf("Invert -> %d\r\n", tft_get_state()->invert);
            } else if (ch == 'g' || ch == 'G') {
                tft_set_bgr(!tft_get_state()->bgr);
                printf("BGR -> %d\r\n", tft_get_state()->bgr);
            } else if (ch == 'a' || ch == 'A') {
                auto_cycle = !auto_cycle;
                last_switch = t0;
                printf("Auto-cycle -> %d\r\n", auto_cycle);
            } else if (ch == 'h' || ch == 'H' || ch == '?') {
                print_help();
            }
        }

        if (auto_cycle && (t0 - last_switch) >= 4000U) {
            scene = (scene + 1) % 6;
            last_switch = t0;
            Cy_GPIO_Inv(CYBSP_USER_LED1_PORT, CYBSP_USER_LED1_PIN);
            printf("[AUTO] scene %d (last %.1f FPS)\r\n", scene, (float)fps_x10 / 10.0f);
        }

        float tf = (float)t0 / 1000.0f;
        switch (scene) {
            case 0: render_diag(fps_x10); break;
            case 1: render_synth(tf, fps_x10); break;
            case 2: render_cube(tf, fps_x10); break;
            case 3: render_plasma(tf, fps_x10); break;
            case 4: render_console(t0, fps_x10, has_sht, has_bmi, has_dps); break;
            case 5:
                if ((t0 - last_hud) >= 250U || last_hud == 0U) {
                    sht_ok = has_sht ? read_sht40(&temp, &rh) : false;
                    last_hud = t0;
                }
                render_hud(temp, rh, sht_ok, bmi_id, dps_id);
                break;
        }

        tft_blit_rgb565_le(g_fb, 0, 0, FB_W, FB_H);
        uint32_t dt = ms_now() - t0;
        if (dt == 0U) dt = 1U;
        fps_x10 = 10000UL / dt;
    }
}
