/* Non-blocking serial output. */
#pragma once
#include <stdint.h>
extern uint32_t link_dropped;
void     link_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
uint32_t link_free(void);
void     link_tick(void);       /* from the 1 ms interrupt */
