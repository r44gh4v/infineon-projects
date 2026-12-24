/* Mailbox between the two cores, in the noncached 256 KB region both can reach.
 * CM33 writes the same JSON lines it sends to the laptop; CM55 plays them. */
#pragma once
#include <stdint.h>

#define SPK_SLOTS 32u
#define SPK_LINE  128u          /* longer lines are cut: only "st" is, after the fields that matter */
#define SPK_SMP   20000u        /* mic recording, 16 kHz mu-law */

typedef struct {
    /* CM33 -> CM55 */
    volatile uint32_t wr, on, smp_seq;
    volatile float    volume;                       /* 0..1 */
    /* CM55 -> CM33 */
    volatile uint32_t rd, frames, underflows, load_max, voices, state;   /* load in 0.1 %, state 1 = running */
    volatile float    peak;
    char    line[SPK_SLOTS][SPK_LINE];
    uint8_t smp[SPK_SMP];
} spk_link_t;

#define SPK ((spk_link_t *)CYMEM_m33_m55_shared_START)
