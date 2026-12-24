/*******************************************************************************
 * tft_spi.c - High-speed SCB10 SPI driver for ST7789P3 / ST7789 / ILI9341
 ******************************************************************************/
#include "tft_spi.h"
#include "cybsp.h"
#include <string.h>

/* J14 (3.3 V VDDIO6) pin map */
#define TFT_SCK_PORT   GPIO_PRT16
#define TFT_SCK_PIN    0U
#define TFT_MOSI_PORT  GPIO_PRT16
#define TFT_MOSI_PIN   1U
#define TFT_MISO_PORT  GPIO_PRT16
#define TFT_MISO_PIN   2U
#define TFT_CS_PORT    GPIO_PRT16
#define TFT_CS_PIN     3U
#define TFT_DC_PORT    GPIO_PRT16
#define TFT_DC_PIN     4U
#define TFT_RST_PORT   GPIO_PRT16
#define TFT_RST_PIN    6U

/* Dedicated peripheral clock divider for SCB10 (Group 1, Instance 0, 8-bit div #2 = free USB_OS_TIMER) */
#define TFT_SPI_HW           SCB10
#define TFT_SPI_CLK_DIV_GRP  ((1U << PERI_PCLK_GR_NUM_Pos) | (0U << PERI_PCLK_INST_NUM_Pos))
#define TFT_SPI_CLK_DIV_TYPE CY_SYSCLK_DIV_8_BIT
#define TFT_SPI_CLK_DIV_NUM  2U
#define TFT_HF10_HZ          100000000UL
#define TFT_SPI_OVERSAMPLE   4UL

static tft_state_t g_state;
static cy_stc_scb_spi_context_t g_spi_ctx;

static inline void cs_low(void)  { Cy_GPIO_Clr(TFT_CS_PORT, TFT_CS_PIN); }
static inline void cs_high(void) { Cy_GPIO_Set(TFT_CS_PORT, TFT_CS_PIN); }
static inline void dc_cmd(void)  { Cy_GPIO_Clr(TFT_DC_PORT, TFT_DC_PIN); }
static inline void dc_data(void) { Cy_GPIO_Set(TFT_DC_PORT, TFT_DC_PIN); }

static void gpio_init_ctrl(void)
{
    Cy_GPIO_Pin_FastInit(TFT_CS_PORT,  TFT_CS_PIN,  CY_GPIO_DM_STRONG_IN_OFF, 1U, HSIOM_SEL_GPIO);
    Cy_GPIO_Pin_FastInit(TFT_DC_PORT,  TFT_DC_PIN,  CY_GPIO_DM_STRONG_IN_OFF, 1U, HSIOM_SEL_GPIO);
    Cy_GPIO_Pin_FastInit(TFT_RST_PORT, TFT_RST_PIN, CY_GPIO_DM_STRONG_IN_OFF, 1U, HSIOM_SEL_GPIO);
    /* Fast slew rate for crisp 25 MHz SPI edges */
    Cy_GPIO_SetSlewRate(TFT_SCK_PORT,  TFT_SCK_PIN,  CY_GPIO_SLEW_FAST);
    Cy_GPIO_SetSlewRate(TFT_MOSI_PORT, TFT_MOSI_PIN, CY_GPIO_SLEW_FAST);
    Cy_GPIO_SetSlewRate(TFT_CS_PORT,   TFT_CS_PIN,   CY_GPIO_SLEW_FAST);
    Cy_GPIO_SetSlewRate(TFT_DC_PORT,   TFT_DC_PIN,   CY_GPIO_SLEW_FAST);
}

static void spi_pins_to_scb(void)
{
    Cy_GPIO_Pin_FastInit(TFT_SCK_PORT,  TFT_SCK_PIN,  CY_GPIO_DM_STRONG_IN_OFF, 0U, P16_0_SCB10_SPI_CLK);
    Cy_GPIO_Pin_FastInit(TFT_MOSI_PORT, TFT_MOSI_PIN, CY_GPIO_DM_STRONG_IN_OFF, 0U, P16_1_SCB10_SPI_MOSI);
    Cy_GPIO_Pin_FastInit(TFT_MISO_PORT, TFT_MISO_PIN, CY_GPIO_DM_HIGHZ,         0U, P16_2_SCB10_SPI_MISO);
    Cy_GPIO_SetSlewRate(TFT_SCK_PORT,  TFT_SCK_PIN,  CY_GPIO_SLEW_FAST);
    Cy_GPIO_SetSlewRate(TFT_MOSI_PORT, TFT_MOSI_PIN, CY_GPIO_SLEW_FAST);
}

static inline void spi_wait_done(void)
{
    /* Wait until TX FIFO is empty AND the shift register finished clocking out */
    while (Cy_SCB_GetNumInTxFifo(TFT_SPI_HW) != 0U) {}
    while ((Cy_SCB_SPI_GetTxFifoStatus(TFT_SPI_HW) & CY_SCB_SPI_TX_EMPTY) == 0U) {}
    while (Cy_SCB_IsTxComplete(TFT_SPI_HW) == false) {}
    /* Clear RX FIFO so it never overflows on write-only streams */
    Cy_SCB_ClearRxFifo(TFT_SPI_HW);
}

static inline void spi_tx_byte(uint8_t b)
{
    while (Cy_SCB_Write(TFT_SPI_HW, b) == 0U) {}
}

/* Push 8-bit command + optional bytes over SCB10 */
void tft_cmd(uint8_t cmd, const uint8_t *data, size_t len)
{
    cs_low();
    dc_cmd();
    Cy_SCB_WriteTxFifo(TFT_SPI_HW, cmd);
    spi_wait_done();

    if (data != NULL && len > 0U) {
        dc_data();
        for (size_t i = 0; i < len; i++) {
            while (Cy_SCB_Write(TFT_SPI_HW, data[i]) == 0U) {}
        }
        spi_wait_done();
    }
    cs_high();
}

/* Slow bit-bang register read (handles MIPI DBI 1-cycle dummy clock cleanly for ST7789P3) */
void tft_read_reg_bb(uint8_t cmd, uint8_t *out, size_t len)
{
    Cy_GPIO_Pin_FastInit(TFT_SCK_PORT,  TFT_SCK_PIN,  CY_GPIO_DM_STRONG_IN_OFF, 0U, HSIOM_SEL_GPIO);
    Cy_GPIO_Pin_FastInit(TFT_MOSI_PORT, TFT_MOSI_PIN, CY_GPIO_DM_STRONG_IN_OFF, 0U, HSIOM_SEL_GPIO);
    Cy_GPIO_Pin_FastInit(TFT_MISO_PORT, TFT_MISO_PIN, CY_GPIO_DM_HIGHZ,         0U, HSIOM_SEL_GPIO);

    cs_low();
    dc_cmd();
    for (int i = 7; i >= 0; i--) {
        if ((cmd >> i) & 1U) Cy_GPIO_Set(TFT_MOSI_PORT, TFT_MOSI_PIN);
        else                 Cy_GPIO_Clr(TFT_MOSI_PORT, TFT_MOSI_PIN);
        Cy_SysLib_DelayUs(2);
        Cy_GPIO_Set(TFT_SCK_PORT, TFT_SCK_PIN);
        Cy_SysLib_DelayUs(2);
        Cy_GPIO_Clr(TFT_SCK_PORT, TFT_SCK_PIN);
    }

    dc_data();
    Cy_SysLib_DelayUs(2);
    /* MIPI DBI dummy clock cycle before multi-byte read */
    Cy_GPIO_Set(TFT_SCK_PORT, TFT_SCK_PIN);
    Cy_SysLib_DelayUs(2);
    Cy_GPIO_Clr(TFT_SCK_PORT, TFT_SCK_PIN);
    Cy_SysLib_DelayUs(2);

    for (size_t j = 0; j < len; j++) {
        uint8_t v = 0;
        for (int b = 0; b < 8; b++) {
            v = (uint8_t)((v << 1) | (Cy_GPIO_Read(TFT_MISO_PORT, TFT_MISO_PIN) & 1U));
            Cy_GPIO_Set(TFT_SCK_PORT, TFT_SCK_PIN);
            Cy_SysLib_DelayUs(2);
            Cy_GPIO_Clr(TFT_SCK_PORT, TFT_SCK_PIN);
            Cy_SysLib_DelayUs(2);
        }
        out[j] = v;
    }
    cs_high();

    /* Restore hardware SCB10 pin mux */
    spi_pins_to_scb();
}

void tft_hard_reset(void)
{
    Cy_GPIO_Set(TFT_RST_PORT, TFT_RST_PIN);
    Cy_SysLib_Delay(10);
    Cy_GPIO_Clr(TFT_RST_PORT, TFT_RST_PIN);
    Cy_SysLib_Delay(20);
    Cy_GPIO_Set(TFT_RST_PORT, TFT_RST_PIN);
    Cy_SysLib_Delay(150);
}

uint32_t tft_set_spi_hz(uint32_t target_hz)
{
    if (target_hz == 0U) {
        target_hz = 25000000UL;
    }
    /* div = round_up(HF10 / (target_hz * oversample)) */
    uint32_t denom = target_hz * TFT_SPI_OVERSAMPLE;
    uint32_t div = (TFT_HF10_HZ + denom - 1U) / denom;
    if (div < 1U)   div = 1U;
    if (div > 256U) div = 256U;

    Cy_SCB_SPI_Disable(TFT_SPI_HW, &g_spi_ctx);
    Cy_SysClk_PeriPclkDisableDivider((en_clk_dst_t)TFT_SPI_CLK_DIV_GRP, TFT_SPI_CLK_DIV_TYPE, TFT_SPI_CLK_DIV_NUM);
    Cy_SysClk_PeriPclkSetDivider((en_clk_dst_t)TFT_SPI_CLK_DIV_GRP, TFT_SPI_CLK_DIV_TYPE, TFT_SPI_CLK_DIV_NUM, div - 1U);
    Cy_SysClk_PeriPclkEnableDivider((en_clk_dst_t)TFT_SPI_CLK_DIV_GRP, TFT_SPI_CLK_DIV_TYPE, TFT_SPI_CLK_DIV_NUM);
    Cy_SCB_SPI_Enable(TFT_SPI_HW);

    g_state.spi_hz = TFT_HF10_HZ / (div * TFT_SPI_OVERSAMPLE);
    return g_state.spi_hz;
}

static void init_scb10(uint32_t target_hz)
{
    Cy_SysClk_PeriGroupSlaveInit(CY_MMIO_SCB10_PERI_NR, CY_MMIO_SCB10_GROUP_NR,
                                 CY_MMIO_SCB10_SLAVE_NR, CY_MMIO_SCB10_CLK_HF_NR);
    Cy_SysClk_PeriPclkAssignDivider(PCLK_SCB10_CLOCK_SCB_EN, TFT_SPI_CLK_DIV_TYPE, TFT_SPI_CLK_DIV_NUM);

    uint32_t denom = (target_hz ? target_hz : 25000000UL) * TFT_SPI_OVERSAMPLE;
    uint32_t div = (TFT_HF10_HZ + denom - 1U) / denom;
    if (div < 1U)   div = 1U;
    if (div > 256U) div = 256U;

    Cy_SysClk_PeriPclkDisableDivider((en_clk_dst_t)TFT_SPI_CLK_DIV_GRP, TFT_SPI_CLK_DIV_TYPE, TFT_SPI_CLK_DIV_NUM);
    Cy_SysClk_PeriPclkSetDivider((en_clk_dst_t)TFT_SPI_CLK_DIV_GRP, TFT_SPI_CLK_DIV_TYPE, TFT_SPI_CLK_DIV_NUM, div - 1U);
    Cy_SysClk_PeriPclkEnableDivider((en_clk_dst_t)TFT_SPI_CLK_DIV_GRP, TFT_SPI_CLK_DIV_TYPE, TFT_SPI_CLK_DIV_NUM);

    static const cy_stc_scb_spi_config_t cfg = {
        .spiMode                  = CY_SCB_SPI_MASTER,
        .subMode                  = CY_SCB_SPI_MOTOROLA,
        .sclkMode                 = CY_SCB_SPI_CPHA0_CPOL0,
        .parity                   = CY_SCB_SPI_PARITY_NONE,
        .dropOnParityError        = false,
        .oversample               = TFT_SPI_OVERSAMPLE,
        .rxDataWidth              = 8UL,
        .txDataWidth              = 8UL,
        .enableMsbFirst           = true,
        .enableInputFilter        = false,
        .enableFreeRunSclk        = false,
        .enableMisoLateSample     = true,
        .enableTransferSeparation = false,
        .ssPolarity               = 0UL,
        .ssSetupDelay             = false,
        .ssHoldDelay              = false,
        .ssInterFrameDelay        = false,
        .enableEzMode             = false,
        .enableExternalClock      = false,
        .enableWakeFromSleep      = false,
        .rxFifoTriggerLevel       = 0UL,
        .rxFifoIntEnableMask      = 0UL,
        .txFifoTriggerLevel       = 0UL,
        .txFifoIntEnableMask      = 0UL,
        .masterSlaveIntEnableMask = 0UL,
    };

    Cy_SCB_SPI_Init(TFT_SPI_HW, &cfg, &g_spi_ctx);
    spi_pins_to_scb();
    Cy_SCB_SPI_Enable(TFT_SPI_HW);

    g_state.spi_hz = TFT_HF10_HZ / (div * TFT_SPI_OVERSAMPLE);
}

static void init_panel(void)
{
    tft_cmd(0x11, NULL, 0); /* SLPOUT */
    Cy_SysLib_Delay(120);

    static const uint8_t colmod = 0x55; /* 16-bit RGB565 */
    tft_cmd(0x3A, &colmod, 1);
    Cy_SysLib_Delay(10);

    if (g_state.driver == TFT_DRV_ILI9341) {
        static const uint8_t c0[] = {0x23};
        static const uint8_t c1[] = {0x10};
        static const uint8_t c5[] = {0x3E, 0x28};
        static const uint8_t c7[] = {0x86};
        static const uint8_t b1[] = {0x00, 0x18};
        static const uint8_t b6[] = {0x08, 0x82, 0x27};
        tft_cmd(0xC0, c0, sizeof(c0));
        tft_cmd(0xC1, c1, sizeof(c1));
        tft_cmd(0xC5, c5, sizeof(c5));
        tft_cmd(0xC7, c7, sizeof(c7));
        tft_cmd(0xB1, b1, sizeof(b1));
        tft_cmd(0xB6, b6, sizeof(b6));
    }
    /* ST7789P3: preserve factory OTP-calibrated VRHS/GAMMA registers,
     * and apply the bench-tuned golden values verified on this panel. */
    if (g_state.driver == TFT_DRV_ST7789P3) {
        static const uint8_t gctrl = 0x35U;
        static const uint8_t vcoms = 0x16U; /* eliminates color spreading (0x14..0x18) */
        static const uint8_t fr2   = 0x1FU; /* cleanest horizontal lines */
        tft_cmd(0xB7, &gctrl, 1);
        tft_cmd(0xBB, &vcoms, 1);
        tft_cmd(0xC6, &fr2, 1);
    }

    tft_cmd(0x13, NULL, 0); /* NORON */
    Cy_SysLib_Delay(10);
    tft_cmd(0x29, NULL, 0); /* DISPON */
    Cy_SysLib_Delay(100);
}

cy_rslt_t tft_init(uint32_t target_hz, uint8_t rotation)
{
    memset(&g_state, 0, sizeof(g_state));
    gpio_init_ctrl();
    init_scb10(target_hz);
    tft_hard_reset();

    uint8_t id04[4] = {0};
    uint8_t idd3[4] = {0};
    tft_read_reg_bb(0x04, id04, 3);
    tft_read_reg_bb(0xD3, idd3, 4);

    if (id04[0] == 0x81U && id04[1] == 0x81U && id04[2] == 0xB3U) {
        g_state.driver = TFT_DRV_ST7789P3;
        memcpy(g_state.id, id04, 3);
    } else if (id04[0] == 0x85U) {
        g_state.driver = TFT_DRV_ST7789;
        memcpy(g_state.id, id04, 3);
    } else if (idd3[1] == 0x93U && idd3[2] == 0x41U) {
        g_state.driver = TFT_DRV_ILI9341;
        memcpy(g_state.id, idd3, 4);
    } else {
        g_state.driver = TFT_DRV_ST7789P3;
        memcpy(g_state.id, id04, 3);
    }

    g_state.bgr = false;
    /* Verified on hardware: this 2.8" ST7789P3 (0x8181B3) is normal-polarity (INVOFF=0x20) */
    g_state.invert = (g_state.driver == TFT_DRV_ST7789);

    init_panel();
    tft_set_rotation(rotation);
    tft_set_inversion(g_state.invert);
    tft_fill(TFT_BLACK);
    return CY_RSLT_SUCCESS;
}

const tft_state_t *tft_get_state(void)
{
    return &g_state;
}

const char *tft_driver_name(tft_driver_t drv)
{
    switch (drv) {
        case TFT_DRV_ST7789P3: return "ST7789P3";
        case TFT_DRV_ST7789:   return "ST7789";
        case TFT_DRV_ILI9341:  return "ILI9341";
        default:               return "UNKNOWN";
    }
}

void tft_set_rotation(uint8_t rot)
{
    static const uint8_t madctl[4] = {0x00, 0x60, 0xC0, 0xA0};
    rot &= 3U;
    g_state.rotation = rot;
    uint8_t v = madctl[rot] | (g_state.bgr ? 0x08U : 0x00U);
    if (rot == 1U || rot == 3U) {
        g_state.width  = TFT_NATIVE_H;
        g_state.height = TFT_NATIVE_W;
    } else {
        g_state.width  = TFT_NATIVE_W;
        g_state.height = TFT_NATIVE_H;
    }
    tft_cmd(0x36, &v, 1);
}

void tft_set_inversion(bool on)
{
    g_state.invert = on;
    tft_cmd(on ? 0x21U : 0x20U, NULL, 0);
}

void tft_set_bgr(bool bgr)
{
    g_state.bgr = bgr;
    tft_set_rotation(g_state.rotation);
}

void tft_sleep(bool enable)
{
    tft_cmd(enable ? 0x10U : 0x11U, NULL, 0);
    Cy_SysLib_Delay(120);
}

void tft_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    uint8_t buf[4];
    cs_low();

    dc_cmd();
    Cy_SCB_WriteTxFifo(TFT_SPI_HW, 0x2AU);
    spi_wait_done();
    dc_data();
    buf[0] = (uint8_t)(x0 >> 8);
    buf[1] = (uint8_t)(x0 & 0xFFU);
    buf[2] = (uint8_t)(x1 >> 8);
    buf[3] = (uint8_t)(x1 & 0xFFU);
    Cy_SCB_WriteTxFifo(TFT_SPI_HW, buf[0]);
    Cy_SCB_WriteTxFifo(TFT_SPI_HW, buf[1]);
    Cy_SCB_WriteTxFifo(TFT_SPI_HW, buf[2]);
    Cy_SCB_WriteTxFifo(TFT_SPI_HW, buf[3]);
    spi_wait_done();

    dc_cmd();
    Cy_SCB_WriteTxFifo(TFT_SPI_HW, 0x2BU);
    spi_wait_done();
    dc_data();
    buf[0] = (uint8_t)(y0 >> 8);
    buf[1] = (uint8_t)(y0 & 0xFFU);
    buf[2] = (uint8_t)(y1 >> 8);
    buf[3] = (uint8_t)(y1 & 0xFFU);
    Cy_SCB_WriteTxFifo(TFT_SPI_HW, buf[0]);
    Cy_SCB_WriteTxFifo(TFT_SPI_HW, buf[1]);
    Cy_SCB_WriteTxFifo(TFT_SPI_HW, buf[2]);
    Cy_SCB_WriteTxFifo(TFT_SPI_HW, buf[3]);
    spi_wait_done();

    dc_cmd();
    Cy_SCB_WriteTxFifo(TFT_SPI_HW, 0x2CU);
    spi_wait_done();
    dc_data();
    /* Leaves CS LOW, DC HIGH for tight FIFO streaming */
}

void tft_fill_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
{
    if (x >= (int32_t)g_state.width || y >= (int32_t)g_state.height || w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > (int32_t)g_state.width)  w = (int32_t)g_state.width - x;
    if (y + h > (int32_t)g_state.height) h = (int32_t)g_state.height - y;
    if (w <= 0 || h <= 0) return;

    tft_set_window((uint16_t)x, (uint16_t)y, (uint16_t)(x + w - 1), (uint16_t)(y + h - 1));

    const uint8_t hi = (uint8_t)(color >> 8);
    const uint8_t lo = (uint8_t)(color & 0xFFU);
    uint32_t count = (uint32_t)w * (uint32_t)h;

    /* Tight direct FIFO register loop saturates 25 MHz SPI completely */
    CySCB_Type *scb = TFT_SPI_HW;
    while (count--) {
        while (((SCB_TX_FIFO_STATUS(scb) & SCB_TX_FIFO_STATUS_USED_Msk) >> SCB_TX_FIFO_STATUS_USED_Pos) >= 126UL) {}
        SCB_TX_FIFO_WR(scb) = hi;
        SCB_TX_FIFO_WR(scb) = lo;
    }
    spi_wait_done();
    cs_high();
}

void tft_fill(uint16_t color)
{
    tft_fill_rect(0, 0, g_state.width, g_state.height, color);
}

void tft_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color, uint16_t thick)
{
    if (thick == 0U) thick = 1U;
    tft_fill_rect(x, y, w, thick, color);
    tft_fill_rect(x, y + h - thick, w, thick, color);
    tft_fill_rect(x, y, thick, h, color);
    tft_fill_rect(x + w - thick, y, thick, h, color);
}

void tft_blit_rgb565_be(const uint16_t *pixels, uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    if (w == 0U || h == 0U) return;
    tft_set_window(x, y, (uint16_t)(x + w - 1U), (uint16_t)(y + h - 1U));
    const uint8_t *p = (const uint8_t *)pixels;
    uint32_t bytes = (uint32_t)w * (uint32_t)h * 2U;
    CySCB_Type *scb = TFT_SPI_HW;
    while (bytes--) {
        while (((SCB_TX_FIFO_STATUS(scb) & SCB_TX_FIFO_STATUS_USED_Msk) >> SCB_TX_FIFO_STATUS_USED_Pos) >= 127UL) {}
        SCB_TX_FIFO_WR(scb) = *p++;
    }
    spi_wait_done();
    cs_high();
}

void tft_blit_rgb565_le(const uint16_t *pixels, uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    if (w == 0U || h == 0U) return;
    tft_set_window(x, y, (uint16_t)(x + w - 1U), (uint16_t)(y + h - 1U));
    uint32_t count = (uint32_t)w * (uint32_t)h;
    CySCB_Type *scb = TFT_SPI_HW;
    while (count--) {
        uint16_t px = *pixels++;
        while (((SCB_TX_FIFO_STATUS(scb) & SCB_TX_FIFO_STATUS_USED_Msk) >> SCB_TX_FIFO_STATUS_USED_Pos) >= 126UL) {}
        SCB_TX_FIFO_WR(scb) = (uint8_t)(px >> 8);
        SCB_TX_FIFO_WR(scb) = (uint8_t)(px & 0xFFU);
    }
    spi_wait_done();
    cs_high();
}

void tft_scroll_def(uint16_t top_fixed, uint16_t scroll_height, uint16_t bottom_fixed)
{
    uint8_t buf[6] = {
        (uint8_t)(top_fixed >> 8),     (uint8_t)(top_fixed & 0xFFU),
        (uint8_t)(scroll_height >> 8), (uint8_t)(scroll_height & 0xFFU),
        (uint8_t)(bottom_fixed >> 8),  (uint8_t)(bottom_fixed & 0xFFU)
    };
    tft_cmd(0x33U, buf, 6);
}

void tft_scroll_pos(uint16_t vsp)
{
    vsp %= TFT_NATIVE_H;
    uint8_t buf[2] = {(uint8_t)(vsp >> 8), (uint8_t)(vsp & 0xFFU)};
    tft_cmd(0x37U, buf, 2);
}

void tft_spi_transfer_raw(const uint8_t *tx, uint8_t *rx, size_t len)
{
    Cy_SCB_ClearRxFifo(TFT_SPI_HW);
    for (size_t i = 0; i < len; i++) {
        uint8_t b = tx ? tx[i] : 0xFFU;
        while (Cy_SCB_Write(TFT_SPI_HW, b) == 0U) {}
        while (Cy_SCB_GetNumInRxFifo(TFT_SPI_HW) == 0U) {}
        uint8_t r = (uint8_t)Cy_SCB_ReadRxFifo(TFT_SPI_HW);
        if (rx) rx[i] = r;
    }
}
