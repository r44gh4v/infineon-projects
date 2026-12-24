/*******************************************************************************
 * e84-lvgl-lab: Modern LVGL v9.5.0 UI on KIT_PSE84_AI + 2.8" ST7789P3 TFT
 *
 * Uses our reusable SCB10 SPI driver (tft_spi.c) with partial dirty-rect
 * double-buffering (2 x 320x40 RGB565 = 50 KB total) for silky-smooth UI.
 *
 * Controls:
 *   - SW1 (P7_0): switch tab (SYNTH -> SENSORS -> SYSTEM)
 *   - UART @ 115200: '0'/'1'/'2' pick tab, 'a' toggle auto-cycle
 *
 * Future touch hook (XPT2046):
 *   Create an lv_indev_t *indev = lv_indev_create();
 *   lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
 *   lv_indev_set_read_cb(indev, xpt2046_read_cb);
 ******************************************************************************/
#include "cybsp.h"
#include "retarget_io_init.h"
#include "tft_spi.h"
#include "lvgl/lvgl.h"
#include <stdio.h>
#include <math.h>

#define CM55_BOOT_WAIT_TIME_USEC  (10U)
#define CM55_APP_BOOT_ADDR        (CYMEM_CM33_0_m55_nvm_START + CYBSP_MCUBOOT_HEADER_SIZE)

#define DISP_W  320U
#define DISP_H  240U
#define BUF_ROWS 40U

/* Partial double-buffers (2 x 25.6 KB = 51.2 KB) */
static uint16_t lv_buf1[DISP_W * BUF_ROWS] __attribute__((aligned(4)));
static uint16_t lv_buf2[DISP_W * BUF_ROWS] __attribute__((aligned(4)));

/* DWT millisecond tick source for LVGL */
static inline void dwt_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}
static uint32_t ms_now(void)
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

static bool read_reg8(uint8_t addr, uint8_t reg, uint8_t *val)
{
    return i2c_write_bytes(addr, &reg, 1) && i2c_read_bytes(addr, val, 1);
}

static bool read_sht40(float *temp_c, float *rh)
{
    uint8_t cmd = 0xFDU, raw[6];
    if (!i2c_write_bytes(0x44U, &cmd, 1)) return false;
    Cy_SysLib_Delay(10);
    if (!i2c_read_bytes(0x44U, raw, 6)) return false;
    uint16_t tr = (uint16_t)((raw[0] << 8) | raw[1]);
    uint16_t hr = (uint16_t)((raw[3] << 8) | raw[4]);
    *temp_c = -45.0f + 175.0f * (float)tr / 65535.0f;
    float h = -6.0f + 125.0f * (float)hr / 65535.0f;
    *rh = (h < 0.0f) ? 0.0f : (h > 100.0f ? 100.0f : h);
    return true;
}

/* LVGL v9 display flush callback -> our SCB10 FIFO-burst driver (byte-swaps on fly!) */
static void tft_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    uint16_t w = (uint16_t)(area->x2 - area->x1 + 1);
    uint16_t h = (uint16_t)(area->y2 - area->y1 + 1);
    tft_blit_rgb565_le((const uint16_t *)px_map, (uint16_t)area->x1, (uint16_t)area->y1, w, h);
    lv_display_flush_ready(disp);
}

/* UI widget handles */
static lv_obj_t *g_tabview;
static lv_obj_t *g_arc_cut, *g_arc_res;
static lv_obj_t *g_lbl_cut, *g_lbl_res;
static lv_obj_t *g_slider_drv;
static lv_obj_t *g_sw_fx;
static lv_obj_t *g_chart;
static lv_chart_series_t *g_ser_t, *g_ser_rh;
static lv_obj_t *g_lbl_temp, *g_lbl_rh;
static lv_obj_t *g_beat_dot;

static void build_ui(bool has_sht, uint8_t bmi_id, uint8_t dps_id)
{
    const tft_state_t *st = tft_get_state();

    /* Modern dark theme */
    lv_theme_t *th = lv_theme_default_init(
        lv_display_get_default(),
        lv_color_hex(0x00E5FF),   /* cyan primary */
        lv_color_hex(0xFF2E93),   /* magenta secondary */
        true,                     /* dark mode */
        &lv_font_montserrat_14
    );
    lv_display_set_theme(lv_display_get_default(), th);

    g_tabview = lv_tabview_create(lv_screen_active());
    lv_tabview_set_tab_bar_position(g_tabview, LV_DIR_TOP);
    lv_tabview_set_tab_bar_size(g_tabview, 34);
    lv_obj_set_style_bg_color(g_tabview, lv_color_hex(0x0B0F1A), 0);

    lv_obj_t *tab_synth = lv_tabview_add_tab(g_tabview, "SYNTH");
    lv_obj_t *tab_sens  = lv_tabview_add_tab(g_tabview, "SENSORS");
    lv_obj_t *tab_sys   = lv_tabview_add_tab(g_tabview, "SYSTEM");

    /* ---------------- Tab 1: SYNTH (handheld music instrument style) ---------------- */
    g_arc_cut = lv_arc_create(tab_synth);
    lv_obj_set_size(g_arc_cut, 108, 108);
    lv_arc_set_range(g_arc_cut, 100, 8000);
    lv_arc_set_value(g_arc_cut, 2400);
    lv_obj_set_style_arc_color(g_arc_cut, lv_color_hex(0x00E5FF), LV_PART_INDICATOR);
    lv_obj_align(g_arc_cut, LV_ALIGN_TOP_LEFT, 16, 4);

    g_lbl_cut = lv_label_create(g_arc_cut);
    lv_label_set_text(g_lbl_cut, "2.4k\nCUT");
    lv_obj_set_style_text_align(g_lbl_cut, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(g_lbl_cut, &lv_font_montserrat_16, 0);
    lv_obj_center(g_lbl_cut);

    g_arc_res = lv_arc_create(tab_synth);
    lv_obj_set_size(g_arc_res, 108, 108);
    lv_arc_set_range(g_arc_res, 0, 100);
    lv_arc_set_value(g_arc_res, 62);
    lv_obj_set_style_arc_color(g_arc_res, lv_color_hex(0xFF2E93), LV_PART_INDICATOR);
    lv_obj_align(g_arc_res, LV_ALIGN_TOP_RIGHT, -16, 4);

    g_lbl_res = lv_label_create(g_arc_res);
    lv_label_set_text(g_lbl_res, "62%\nRES");
    lv_obj_set_style_text_align(g_lbl_res, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(g_lbl_res, &lv_font_montserrat_16, 0);
    lv_obj_center(g_lbl_res);

    lv_obj_t *lbl_drv = lv_label_create(tab_synth);
    lv_label_set_text(lbl_drv, "DRIVE");
    lv_obj_set_style_text_color(lbl_drv, lv_color_hex(0xA0B0D0), 0);
    lv_obj_align(lbl_drv, LV_ALIGN_BOTTOM_LEFT, 12, -56);

    g_slider_drv = lv_slider_create(tab_synth);
    lv_obj_set_width(g_slider_drv, 196);
    lv_slider_set_value(g_slider_drv, 45, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(g_slider_drv, lv_color_hex(0xFFB300), LV_PART_INDICATOR);
    lv_obj_align(g_slider_drv, LV_ALIGN_BOTTOM_LEFT, 12, -32);

    g_sw_fx = lv_switch_create(tab_synth);
    lv_obj_add_state(g_sw_fx, LV_STATE_CHECKED);
    lv_obj_align(g_sw_fx, LV_ALIGN_BOTTOM_RIGHT, -14, -28);

    g_beat_dot = lv_obj_create(tab_synth);
    lv_obj_set_size(g_beat_dot, 18, 18);
    lv_obj_set_style_radius(g_beat_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(g_beat_dot, 0, 0);
    lv_obj_set_style_bg_color(g_beat_dot, lv_color_hex(0xFFB300), 0);
    lv_obj_align(g_beat_dot, LV_ALIGN_TOP_MID, 0, 48);

    /* ---------------- Tab 2: SENSORS (live chart + cards) ---------------- */
    g_lbl_temp = lv_label_create(tab_sens);
    lv_label_set_text(g_lbl_temp, has_sht ? "TEMP --.- C" : "SHT40 N/A");
    lv_obj_set_style_text_font(g_lbl_temp, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(g_lbl_temp, lv_color_hex(0xFF9F1C), 0);
    lv_obj_align(g_lbl_temp, LV_ALIGN_TOP_LEFT, 8, 4);

    g_lbl_rh = lv_label_create(tab_sens);
    lv_label_set_text(g_lbl_rh, has_sht ? "RH --% " : "--");
    lv_obj_set_style_text_font(g_lbl_rh, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(g_lbl_rh, lv_color_hex(0x00E5FF), 0);
    lv_obj_align(g_lbl_rh, LV_ALIGN_TOP_RIGHT, -8, 4);

    g_chart = lv_chart_create(tab_sens);
    lv_obj_set_size(g_chart, 290, 114);
    lv_obj_align(g_chart, LV_ALIGN_BOTTOM_MID, 0, -24);
    lv_chart_set_type(g_chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(g_chart, 28);
    lv_chart_set_range(g_chart, LV_CHART_AXIS_PRIMARY_Y, 20, 50);
    lv_chart_set_div_line_count(g_chart, 4, 6);
    g_ser_t  = lv_chart_add_series(g_chart, lv_color_hex(0xFF9F1C), LV_CHART_AXIS_PRIMARY_Y);
    g_ser_rh = lv_chart_add_series(g_chart, lv_color_hex(0x00E5FF), LV_CHART_AXIS_PRIMARY_Y);

    /* ---------------- Tab 3: SYSTEM (info + spinner) ---------------- */
    lv_obj_t *sp = lv_spinner_create(tab_sys);
    lv_obj_set_size(sp, 58, 58);
    lv_obj_align(sp, LV_ALIGN_TOP_RIGHT, -12, 10);

    lv_obj_t *info = lv_label_create(tab_sys);
    char buf[220];
    snprintf(buf, sizeof(buf),
             "KIT_PSE84_AI  LVGL v9.5.0\n"
             "Panel: %s (%02X%02X%02X)\n"
             "Bus: SCB10 SPI %.1f MHz\n"
             "Draw bufs: 2 x 320x40 (50 KB)\n"
             "BMI270: 0x%02X   DPS368: 0x%02X\n"
             "SW1: Next Tab | Touch: Ready",
             tft_driver_name(st->driver), st->id[0], st->id[1], st->id[2],
             (float)st->spi_hz / 1e6f, bmi_id, dps_id);
    lv_label_set_text(info, buf);
    lv_obj_set_style_text_font(info, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_line_space(info, 6, 0);
    lv_obj_align(info, LV_ALIGN_TOP_LEFT, 8, 8);
}

int main(void)
{
    if (cybsp_init() != CY_RSLT_SUCCESS) handle_app_error();
    __enable_irq();
    dwt_init();
    init_retarget_io();

    printf("\r\n=== KIT_PSE84_AI LVGL v9.5.0 Demo (SCB10 25 MHz) ===\r\n");
    Cy_SysEnableCM55(MXCM55, CM55_APP_BOOT_ADDR, CM55_BOOT_WAIT_TIME_USEC);
    Cy_GPIO_Pin_FastInit(CYBSP_USER_BTN_PORT, CYBSP_USER_BTN_PIN, CY_GPIO_DM_PULLUP, 1U, HSIOM_SEL_GPIO);

    tft_init(25000000UL, 1U);
    i2c_sensor_init();
    bool has_sht = i2c_probe(0x44U);
    uint8_t bmi_id = 0, dps_id = 0;
    if (i2c_probe(0x68U)) read_reg8(0x68U, 0x00U, &bmi_id);
    if (i2c_probe(0x77U)) read_reg8(0x77U, 0x0DU, &dps_id);

    /* Init LVGL v9.5.0 */
    lv_init();
    lv_tick_set_cb(ms_now);

    lv_display_t *disp = lv_display_create(DISP_W, DISP_H);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(disp, tft_flush_cb);
    lv_display_set_buffers(disp, lv_buf1, lv_buf2, sizeof(lv_buf1), LV_DISPLAY_RENDER_MODE_PARTIAL);

    build_ui(has_sht, bmi_id, dps_id);
    printf("LVGL ready! SW1=next tab, UART '0'/'1'/'2'=tab, 'a'=auto-cycle\r\n");

    uint32_t tab = 0;
    uint8_t vcoms = 0x16U;
    uint8_t fr_idx = 5U; /* 0x1F bench-tuned default */
    static const uint8_t fr_vals[] = {0x01U, 0x05U, 0x09U, 0x0FU, 0x17U, 0x1FU};
    uint8_t inv_idx = 0U;
    static const uint8_t gctrl_vals[] = {0x35U, 0x00U, 0x56U, 0x75U};
    uint8_t gc_idx = 0U;
    bool auto_cycle = false; /* start on SYNTH tab for crisp visual inspection */
    uint32_t last_tab = ms_now();
    uint32_t last_anim = 0;
    uint32_t last_sens = 0;
    bool prev_btn = true;
    printf("Tuning: '0'/'1'/'2'=tab 'a'=auto '+'/'-'=VCOMS(0x%02X) 'k'=FRCTRL2 'v'=INVCTR(0xB4) 'g'=GCTRL(0xB7) 'b'=BGR 'i'=inv 'c'=scrub\r\n", vcoms);

    for (;;) {
        uint32_t now = ms_now();

        bool btn = (Cy_GPIO_Read(CYBSP_USER_BTN_PORT, CYBSP_USER_BTN_PIN) != 0U);
        if (!btn && prev_btn) {
            tab = (tab + 1U) % 3U;
            auto_cycle = false;
            lv_tabview_set_active(g_tabview, tab, LV_ANIM_ON);
            printf("SW1 -> tab %lu\r\n", tab);
        }
        prev_btn = btn;

        if (Cy_SCB_UART_GetNumInRxFifo(CYBSP_DEBUG_UART_HW) > 0U) {
            char ch = (char)Cy_SCB_ReadRxFifo(CYBSP_DEBUG_UART_HW);
            if (ch >= '0' && ch <= '2') {
                tab = (uint32_t)(ch - '0');
                auto_cycle = false;
                lv_tabview_set_active(g_tabview, tab, LV_ANIM_ON);
                printf("Tab -> %lu\r\n", tab);
            } else if (ch == 'a' || ch == 'A') {
                auto_cycle = !auto_cycle;
                last_tab = now;
                printf("Auto -> %d\r\n", auto_cycle);
            } else if (ch == 'k' || ch == 'K') {
                fr_idx = (uint8_t)((fr_idx + 1U) % sizeof(fr_vals));
                uint8_t fr = fr_vals[fr_idx];
                tft_cmd(0xC6, &fr, 1);
                printf("FRCTRL2(0xC6) -> 0x%02X\r\n", fr);
            } else if (ch == 'v' || ch == 'V') {
                inv_idx = (uint8_t)((inv_idx + 1U) & 7U);
                tft_cmd(0xB4, &inv_idx, 1);
                printf("INVCTR(0xB4) -> 0x%02X\r\n", inv_idx);
            } else if (ch == 'g' || ch == 'G') {
                gc_idx = (uint8_t)((gc_idx + 1U) % sizeof(gctrl_vals));
                uint8_t gc = gctrl_vals[gc_idx];
                tft_cmd(0xB7, &gc, 1);
                printf("GCTRL(0xB7) -> 0x%02X\r\n", gc);
            } else if (ch == 'b' || ch == 'B') {
                tft_set_bgr(!tft_get_state()->bgr);
                printf("BGR -> %d\r\n", tft_get_state()->bgr);
            } else if (ch == 'i' || ch == 'I') {
                tft_set_inversion(!tft_get_state()->invert);
                printf("Invert -> %d\r\n", tft_get_state()->invert);
            } else if (ch == '+' || ch == '=') {
                if (vcoms < 0x3FU) vcoms++;
                tft_cmd(0xBB, &vcoms, 1);
                printf("VCOMS(0xBB) -> 0x%02X\r\n", vcoms);
            } else if (ch == '-' || ch == '_') {
                if (vcoms > 0x00U) vcoms--;
                tft_cmd(0xBB, &vcoms, 1);
                printf("VCOMS(0xBB) -> 0x%02X\r\n", vcoms);
            } else if (ch == 'c' || ch == 'C') {
                tft_fill(TFT_WHITE); Cy_SysLib_Delay(150);
                tft_fill(TFT_BLACK); Cy_SysLib_Delay(150);
                lv_obj_invalidate(lv_screen_active());
                printf("Scrubbed!\r\n");
            }
        }

        if (auto_cycle && (now - last_tab) >= 5000U) {
            tab = (tab + 1U) % 3U;
            last_tab = now;
            lv_tabview_set_active(g_tabview, tab, LV_ANIM_ON);
            Cy_GPIO_Inv(CYBSP_USER_LED1_PORT, CYBSP_USER_LED1_PIN);
        }

        /* Animate synth gauges smoothly at ~10 Hz (crisper labels!) */
        if ((now - last_anim) >= 100U) {
            last_anim = now;
            float t = (float)now / 1000.0f;
            int cut = 400 + (int)((0.5f + 0.5f * sinf(t * 1.4f)) * 7200.0f);
            int res = 15 + (int)((0.5f + 0.5f * cosf(t * 1.9f)) * 80.0f);
            int drv = (int)((0.5f + 0.5f * sinf(t * 0.9f)) * 100.0f);
            lv_arc_set_value(g_arc_cut, cut);
            lv_arc_set_value(g_arc_res, res);
            lv_slider_set_value(g_slider_drv, drv, LV_ANIM_OFF);

            char s1[20], s2[20];
            snprintf(s1, sizeof(s1), "%d.%dk\nCUT", cut / 1000, (cut % 1000) / 100);
            snprintf(s2, sizeof(s2), "%d%%\nRES", res);
            lv_label_set_text(g_lbl_cut, s1);
            lv_label_set_text(g_lbl_res, s2);

            bool beat_on = ((now % 500U) < 130U);
            lv_obj_set_style_bg_color(g_beat_dot, beat_on ? lv_color_hex(0x00FF99) : lv_color_hex(0x283248), 0);
        }

        /* Update real SHT40 chart every 400 ms */
        if (has_sht && (now - last_sens) >= 400U) {
            last_sens = now;
            float temp = 0.0f, rh = 0.0f;
            if (read_sht40(&temp, &rh)) {
                char bt[24], br[24];
                snprintf(bt, sizeof(bt), "T %.1f C", temp);
                snprintf(br, sizeof(br), "RH %.0f%%", rh);
                lv_label_set_text(g_lbl_temp, bt);
                lv_label_set_text(g_lbl_rh, br);
                lv_chart_set_next_value(g_chart, g_ser_t, (int32_t)temp);
                lv_chart_set_next_value(g_chart, g_ser_rh, (int32_t)rh);
            }
        }

        uint32_t wait_ms = lv_timer_handler();
        if (wait_ms > 5U) wait_ms = 5U;
        Cy_SysLib_Delay(wait_ms);
    }
}
