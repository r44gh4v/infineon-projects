/* BGT60TR13C on SCB3 SPI, gesture preset. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

extern uint32_t millis(void);

typedef struct { bool ok; uint32_t frames, errors, recoveries, read_us; } radar_hw_t;
extern radar_hw_t radar_hw;

bool radar_hw_start(void);
void radar_hw_stop(void);
/* Returns true when frame[RD_FRAME] holds a new frame. Also runs the stall watchdog. */
bool radar_hw_poll(uint16_t *frame);
