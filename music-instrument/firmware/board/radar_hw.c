/* Bring-up and bounded resets are carried over from e84-shell 0.5.1. The FIFO is read by DMA with a
 * timeout (the vendor interrupt FIFO read can hang forever after an SCB RX overflow). */
#include "radar_hw.h"
#include "radar_dsp.h"
#include "radar_regs_gesture.h"
#include "cybsp.h"
#include "xensiv_bgt60trxx_mtb.h"
#include "xensiv_bgt60trxx_platform.h"
#include <string.h>

#ifndef XENSIV_BGT60TRXX_REG_FIFO_TR13C
#define XENSIV_BGT60TRXX_REG_FIFO_TR13C (0x60U)
#endif

radar_hw_t radar_hw;

static xensiv_bgt60trxx_mtb_t   radar;
static cy_stc_scb_spi_context_t spi_ctx;
static uint32_t watch_ms;
static bool dma_setup(void);

static void spi_isr(void) { Cy_SCB_SPI_Interrupt(CYBSP_SPI_CONTROLLER_HW, &spi_ctx); }

static int32_t soft_reset(xensiv_bgt60trxx_reset_t type)
{
    uint32_t v = 0;
    int32_t r = xensiv_bgt60trxx_get_reg(&radar.dev, XENSIV_BGT60TRXX_REG_MAIN, &v);
    if (r == XENSIV_BGT60TRXX_STATUS_OK) { r = xensiv_bgt60trxx_set_reg(&radar.dev, XENSIV_BGT60TRXX_REG_MAIN, v | (uint32_t)type); }
    for (uint32_t i = 0; (r == XENSIV_BGT60TRXX_STATUS_OK) && (i < 2000u); i++) {
        r = xensiv_bgt60trxx_get_reg(&radar.dev, XENSIV_BGT60TRXX_REG_MAIN, &v);
        if ((r == XENSIV_BGT60TRXX_STATUS_OK) && ((v & (uint32_t)type) == 0u)) {
            Cy_SysLib_Delay(10u);
            return XENSIV_BGT60TRXX_STATUS_OK;
        }
    }
    return (r == XENSIV_BGT60TRXX_STATUS_OK) ? XENSIV_BGT60TRXX_STATUS_TIMEOUT_ERROR : r;
}

static bool restart(void)
{
    (void)soft_reset(XENSIV_BGT60TRXX_RESET_FSM);
    if (soft_reset(XENSIV_BGT60TRXX_RESET_FIFO) != XENSIV_BGT60TRXX_STATUS_OK) { return false; }
    Cy_GPIO_ClearInterrupt(CYBSP_RADAR_INT_PORT, CYBSP_RADAR_INT_PIN);
    return xensiv_bgt60trxx_start_frame(&radar.dev, true) == XENSIV_BGT60TRXX_STATUS_OK;
}

static bool configure(void)
{
    radar.dev.iface = &radar.iface;
    radar.dev.high_speed = false;
    xensiv_bgt60trxx_platform_spi_cs_set(&radar.iface, true);
    xensiv_bgt60trxx_platform_rst_set(&radar.iface, false);
    Cy_SysLib_Delay(1u);
    xensiv_bgt60trxx_platform_rst_set(&radar.iface, true);
    Cy_SysLib_Delay(1u);
    uint32_t id = 0;
    if (xensiv_bgt60trxx_get_reg(&radar.dev, XENSIV_BGT60TRXX_REG_CHIP_ID, &id) != XENSIV_BGT60TRXX_STATUS_OK) { return false; }
    if ((id == 0u) || ((id & 0x00FFFFFFu) == 0x00FFFFFFu)) { return false; }
    if (soft_reset(XENSIV_BGT60TRXX_RESET_SW) != XENSIV_BGT60TRXX_STATUS_OK) { return false; }
    if (xensiv_bgt60trxx_mtb_init(&radar, radar_gesture_regs, 38) != CY_RSLT_SUCCESS) { return false; }
    if (xensiv_bgt60trxx_mtb_interrupt_init(&radar, RD_FRAME) != CY_RSLT_SUCCESS) { return false; }
    Cy_GPIO_SetInterruptMask(CYBSP_RADAR_INT_PORT, CYBSP_RADAR_INT_PIN, 0u);   /* we poll the pin level */
    Cy_GPIO_ClearInterrupt(CYBSP_RADAR_INT_PORT, CYBSP_RADAR_INT_PIN);
    return restart();
}

bool radar_hw_start(void)
{
    static bool spi_ready = false;
    if (!spi_ready) {
        if (Cy_SCB_SPI_Init(CYBSP_SPI_CONTROLLER_HW, &CYBSP_SPI_CONTROLLER_config, &spi_ctx) != CY_SCB_SPI_SUCCESS) { return false; }
        const cy_stc_sysint_t irq = { .intrSrc = CYBSP_SPI_CONTROLLER_IRQ, .intrPriority = 2U };
        Cy_SysInt_Init(&irq, spi_isr);
        NVIC_EnableIRQ(irq.intrSrc);
        Cy_SCB_SPI_SetActiveSlaveSelect(CYBSP_SPI_CONTROLLER_HW, CY_SCB_SPI_SLAVE_SELECT1);
        Cy_SCB_SPI_Enable(CYBSP_SPI_CONTROLLER_HW);
        radar.iface.scb_inst = CYBSP_SPI_CONTROLLER_HW;
        radar.iface.spi      = &spi_ctx;
        radar.iface.sel_port = CYBSP_RSPI_CS_PORT;       radar.iface.sel_pin = CYBSP_RSPI_CS_PIN;
        radar.iface.rst_port = CYBSP_RADAR_RESET_PORT;   radar.iface.rst_pin = CYBSP_RADAR_RESET_PIN;
        radar.iface.irq_port = CYBSP_RADAR_INT_PORT;     radar.iface.irq_pin = CYBSP_RADAR_INT_PIN;
        radar.iface.irq_num  = CYBSP_RADAR_INT_IRQ;
        Cy_GPIO_SetSlewRate(CYBSP_RSPI_MOSI_PORT, CYBSP_RSPI_MOSI_PIN, CY_GPIO_SLEW_FAST);
        Cy_GPIO_SetDriveSel(CYBSP_RSPI_MOSI_PORT, CYBSP_RSPI_MOSI_PIN, CY_GPIO_DRIVE_1_8);
        Cy_GPIO_SetSlewRate(CYBSP_RSPI_CLK_PORT, CYBSP_RSPI_CLK_PIN, CY_GPIO_SLEW_FAST);
        Cy_GPIO_SetDriveSel(CYBSP_RSPI_CLK_PORT, CYBSP_RSPI_CLK_PIN, CY_GPIO_DRIVE_1_8);
        if (!dma_setup()) { return false; }
        spi_ready = true;
    }
    radar_hw.ok = configure();
    watch_ms = millis();
    return radar_hw.ok;
}

void radar_hw_stop(void)
{
    if (radar.iface.rst_port != NULL) { xensiv_bgt60trxx_platform_rst_set(&radar.iface, false); }
    radar_hw.ok = false;
}

/* 6144 12-bit words come in by DMA: one channel clocks zeros out, a higher-priority one empties the RX FIFO. */
#define DMA         DW0
#define CH_RX       4u
#define CH_TX       5u
#define BURST       32u
static cy_stc_dma_descriptor_t d_rx, d_tx;
static uint16_t zero;                 /* must be in RAM: DMA cannot read the flash */
static bool     reading;
static uint32_t t_read;

static bool dma_setup(void)
{
    static const cy_stc_dma_channel_config_t rx = { .descriptor = &d_rx, .preemptable = false, .priority = 0U, .enable = false, .bufferable = false };
    static const cy_stc_dma_channel_config_t tx = { .descriptor = &d_tx, .preemptable = true, .priority = 2U, .enable = false, .bufferable = false };
    if (Cy_DMA_Channel_Init(DMA, CH_RX, &rx) != CY_DMA_SUCCESS || Cy_DMA_Channel_Init(DMA, CH_TX, &tx) != CY_DMA_SUCCESS) { return false; }
    Cy_DMA_Channel_SetInterruptMask(DMA, CH_RX, CY_DMA_INTR_MASK);
    Cy_DMA_Enable(DMA);
    return Cy_TrigMux_Connect(PERI_0_TRIG_IN_MUX_0_SCB_RX_TR_OUT3, PERI_0_TRIG_OUT_MUX_0_PDMA0_TR_IN4, false, TRIGGER_TYPE_LEVEL) == CY_TRIGMUX_SUCCESS &&
           Cy_TrigMux_Connect(PERI_0_TRIG_IN_MUX_0_SCB_TX_TR_OUT3, PERI_0_TRIG_OUT_MUX_0_PDMA0_TR_IN5, false, TRIGGER_TYPE_LEVEL) == CY_TRIGMUX_SUCCESS;
}

static bool read_start(uint16_t *dst)
{
    CySCB_Type *b = CYBSP_SPI_CONTROLLER_HW;
    uint32_t gsr0 = 0;
    uint32_t cmd  = xensiv_bgt60trxx_platform_word_reverse(0xFF000000UL | (XENSIV_BGT60TRXX_REG_FIFO_TR13C << 17));

    xensiv_bgt60trxx_platform_spi_cs_set(&radar.iface, false);
    int32_t r = xensiv_bgt60trxx_platform_spi_transfer(&radar.iface, (uint8_t *)&cmd, (uint8_t *)&gsr0, 4u);
    if ((r != XENSIV_BGT60TRXX_STATUS_OK) ||
        (gsr0 & (XENSIV_BGT60TRXX_REG_GSR0_FOU_ERR_MSK | XENSIV_BGT60TRXX_REG_GSR0_SPI_BURST_ERR_MSK |
                 XENSIV_BGT60TRXX_REG_GSR0_CLK_NUM_ERR_MSK)) != 0u) {
        xensiv_bgt60trxx_platform_spi_cs_set(&radar.iface, true);
        return false;
    }
    cy_stc_dma_descriptor_config_t d = {
        .retrigger = CY_DMA_RETRIG_16CYC, .interruptType = CY_DMA_DESCR, .triggerOutType = CY_DMA_DESCR,
        .channelState = CY_DMA_CHANNEL_DISABLED, .triggerInType = CY_DMA_X_LOOP, .dataSize = CY_DMA_HALFWORD,
        .srcTransferSize = CY_DMA_TRANSFER_SIZE_WORD, .dstTransferSize = CY_DMA_TRANSFER_SIZE_DATA,
        .descriptorType = CY_DMA_2D_TRANSFER, .srcAddress = (void *)(uintptr_t)&SCB_RX_FIFO_RD(b), .dstAddress = dst,
        .srcXincrement = 0, .dstXincrement = 1, .xCount = BURST,
        .srcYincrement = 0, .dstYincrement = BURST, .yCount = RD_FRAME / BURST, .nextDescriptor = NULL };
    (void)Cy_DMA_Descriptor_Init(&d_rx, &d);
    d.srcTransferSize = CY_DMA_TRANSFER_SIZE_DATA;  d.dstTransferSize = CY_DMA_TRANSFER_SIZE_WORD;
    d.srcAddress = &zero;        d.dstAddress = (void *)&SCB_TX_FIFO_WR(b);
    d.dstXincrement = 0;                            d.dstYincrement = 0;
    (void)Cy_DMA_Descriptor_Init(&d_tx, &d);

    CY_REG32_CLR_SET(SCB_TX_CTRL(b), SCB_TX_CTRL_DATA_WIDTH, 11u);
    CY_REG32_CLR_SET(SCB_RX_CTRL(b), SCB_RX_CTRL_DATA_WIDTH, 11u);
    Cy_SCB_SetByteMode(b, false);
    Cy_SCB_SPI_ClearRxFifoStatus(b, CY_SCB_SPI_RX_OVERFLOW);
    Cy_SCB_SetRxFifoLevel(b, BURST - 1u);
    Cy_SCB_SetTxFifoLevel(b, BURST);
    Cy_DMA_Channel_ClearInterrupt(DMA, CH_RX);
    __DSB();
    Cy_DMA_Channel_SetDescriptor(DMA, CH_RX, &d_rx);
    Cy_DMA_Channel_SetDescriptor(DMA, CH_TX, &d_tx);
    Cy_DMA_Channel_Enable(DMA, CH_RX);
    Cy_DMA_Channel_Enable(DMA, CH_TX);
    t_read = DWT->CYCCNT;
    return true;
}

uint32_t radar_dma_cause;              /* debugging: rx, tx cause and FIFO fill of the last failure */
static void read_failed(void)
{
    CySCB_Type *b = CYBSP_SPI_CONTROLLER_HW;
    radar_dma_cause = (uint32_t)Cy_DMA_Channel_GetStatus(DMA, CH_RX) << 24 | (uint32_t)Cy_DMA_Channel_GetStatus(DMA, CH_TX) << 16 | Cy_SCB_GetNumInTxFifo(b) << 8 | Cy_SCB_GetNumInRxFifo(b);
    Cy_DMA_Channel_Disable(DMA, CH_TX);
    Cy_DMA_Channel_Disable(DMA, CH_RX);
    Cy_SCB_SPI_ClearTxFifo(b);
    Cy_SysLib_DelayUs(5u);
    Cy_SCB_SPI_ClearRxFifo(b);
    Cy_SCB_SPI_ClearRxFifoStatus(b, CY_SCB_SPI_RX_OVERFLOW);
    xensiv_bgt60trxx_platform_spi_cs_set(&radar.iface, true);
    radar_hw.errors++;
    (void)restart();
}

/* Never waits: starts a background read when the chip has a frame, true once that frame is in `frame`. */
bool radar_hw_poll(uint16_t *frame)
{
    if (!radar_hw.ok) { return false; }
    if (reading) {
        uint32_t us = (DWT->CYCCNT - t_read) / (SystemCoreClock / 1000000u);
        if (Cy_DMA_Channel_GetInterruptStatus(DMA, CH_RX) == 0u) {
            if (us > 20000u) { reading = false; read_failed(); }
            return false;
        }
        reading = false;
        bool good = Cy_DMA_Channel_GetStatus(DMA, CH_RX) == CY_DMA_INTR_CAUSE_COMPLETION &&
                    (Cy_SCB_SPI_GetRxFifoStatus(CYBSP_SPI_CONTROLLER_HW) & CY_SCB_SPI_RX_OVERFLOW) == 0u;
        Cy_DMA_Channel_ClearInterrupt(DMA, CH_RX);
        if (!good) { read_failed(); return false; }
        xensiv_bgt60trxx_platform_spi_cs_set(&radar.iface, true);
        radar_hw.read_us = us;
        watch_ms = millis();
        radar_hw.frames++;
        return true;
    }
    if (!Cy_GPIO_Read(CYBSP_RADAR_INT_PORT, CYBSP_RADAR_INT_PIN)) {
        if (millis() - watch_ms > 1000u) {          /* stalled: reconfigure (at most once a second) */
            if (configure()) { radar_hw.recoveries++; }
            watch_ms = millis();
        }
        return false;
    }
    Cy_GPIO_ClearInterrupt(CYBSP_RADAR_INT_PORT, CYBSP_RADAR_INT_PIN);
    if (read_start(frame)) { reading = true; } else { radar_hw.errors++; (void)restart(); }
    return false;
}
