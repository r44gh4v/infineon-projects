/* Audio core (CM55): renders the synth and feeds the DAC over I2S, 48 kHz.
 * The TDM FIFO asks for 32 frames at a time, so sound follows a message within about 2 ms. */
#include "cybsp.h"
#include "cy_pdl.h"
#include "spk_link.h"
#include "synth.h"

#define TX        CYBSP_TDM_CONTROLLER_0_TX_HW
#define FIFO_WORDS (2u * SYNTH_BLOCK)

static void audio_isr(void)
{
    uint32_t c0 = DWT->CYCCNT;
    if (Cy_AudioTDM_GetTxInterruptStatusMasked(TX) & CY_TDM_INTR_TX_FIFO_UNDERFLOW) { SPK->underflows++; }
    while (SPK->rd != SPK->wr) {
        __DMB();
        synth_msg(SPK->line[SPK->rd % SPK_SLOTS]);
        SPK->rd++;
    }
    synth_volume(SPK->volume, SPK->on != 0u);
    int16_t b[SYNTH_BLOCK];
    synth_render(b);
    for (int i = 0; i < SYNTH_BLOCK; i++) {
        Cy_AudioTDM_WriteTxData(TX, (uint16_t)b[i]);
        Cy_AudioTDM_WriteTxData(TX, (uint16_t)b[i]);
    }
    Cy_AudioTDM_ClearTxInterrupt(TX, CY_TDM_INTR_TX_MASK);
    SPK->frames += SYNTH_BLOCK;
    uint32_t load = (uint32_t)((uint64_t)(DWT->CYCCNT - c0) * 1000u * (SYNTH_RATE / SYNTH_BLOCK) / SystemCoreClock);
    if (load > SPK->load_max) { SPK->load_max = load; }
}

int main(void)
{
    if (cybsp_init() != CY_RSLT_SUCCESS) { for (;;) { } }
    __set_FPSCR(__get_FPSCR() | (1u << 24));            /* flush denormals: fading tails stay cheap */
    FPU->FPDSCR |= 1u << 24;
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    synth_init();

    cy_stc_tdm_config_tx_t tx = CYBSP_TDM_CONTROLLER_0_tx_config;
    tx.clkDiv = 8;                                      /* 12.288 MHz master clock / 8 = 32 bits x 48 kHz */
    tx.fifoTriggerLevel = FIFO_WORDS;
    const cy_stc_tdm_config_t cfg = { .tx_config = &tx, .rx_config = &CYBSP_TDM_CONTROLLER_0_rx_config };
    if (Cy_AudioTDM_Init(CYBSP_TDM_CONTROLLER_0_HW, &cfg) != CY_TDM_SUCCESS) { SPK->state = 2; for (;;) { __WFI(); } }
    const cy_stc_sysint_t irq = { .intrSrc = CYBSP_TDM_CONTROLLER_0_TX_IRQ, .intrPriority = 2U };
    Cy_SysInt_Init(&irq, audio_isr);
    Cy_AudioTDM_EnableTx(TX);
    for (uint32_t i = 0; i < 2u * FIFO_WORDS; i++) { Cy_AudioTDM_WriteTxData(TX, 0u); }
    Cy_AudioTDM_ClearTxInterrupt(TX, CY_TDM_INTR_TX_MASK);
    Cy_AudioTDM_SetTxInterruptMask(TX, CY_TDM_INTR_TX_FIFO_TRIGGER | CY_TDM_INTR_TX_FIFO_UNDERFLOW);
    NVIC_EnableIRQ(irq.intrSrc);
    __enable_irq();
    Cy_AudioTDM_ActivateTx(TX);
    SPK->state = 1;

    uint32_t seq = 0, t_peak = 0;
    for (;;) {
        __WFI();
        if (SPK->smp_seq != seq) { seq = SPK->smp_seq; synth_sample(SPK->smp, SPK_SMP); }
        if (SPK->frames - t_peak >= SYNTH_RATE / 10u) {
            t_peak = SPK->frames;
            SPK->peak = synth_peak();
            SPK->voices = (uint32_t)synth_voices();
        }
    }
}
