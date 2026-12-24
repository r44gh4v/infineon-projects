/* Serial output through a ring buffer. The 1 ms tick tops up the UART FIFO (128 bytes = 1.28 ms at
 * 1 Mbaud), so sending a message never makes the instrument wait. */
#include "link.h"
#include "cybsp.h"
#include <stdarg.h>
#include <stdio.h>

#define RING 4096u
static uint8_t ring[RING];
static volatile uint32_t head, tail;
uint32_t link_dropped;

uint32_t link_free(void) { return RING - 1u - (head - tail); }

void link_tick(void)
{
    uint32_t room = 128u - Cy_SCB_GetNumInTxFifo(CYBSP_DEBUG_UART_HW);
    while (room-- && tail != head) { Cy_SCB_WriteTxFifo(CYBSP_DEBUG_UART_HW, ring[tail++ % RING]); }
}

void link_printf(const char *fmt, ...)
{
    static char b[720];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    if (n < 0) { return; }
    if (n > (int)sizeof b - 1) { n = (int)sizeof b - 1; }
    if ((uint32_t)n > link_free()) { link_dropped++; return; }     /* whole message or nothing */
    for (int i = 0; i < n; i++) { ring[(head + (uint32_t)i) % RING] = (uint8_t)b[i]; }
    __DMB();
    head += (uint32_t)n;
}
