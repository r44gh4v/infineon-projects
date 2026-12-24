/* 320x240 RGB565 framebuffer; changed areas are sent to the TFT in the background. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

extern uint16_t display_fb[320 * 240];
typedef struct { uint32_t xfer_us, pixels; } display_stat_t;      /* of the last frame */
extern display_stat_t display_stat;

bool display_init(uint32_t spi_hz);
void display_commit(void);      /* framebuffer is ready; do not draw again until display_busy() is false */
bool display_busy(void);
void display_invalidate(void);  /* resend everything on the next commit */
