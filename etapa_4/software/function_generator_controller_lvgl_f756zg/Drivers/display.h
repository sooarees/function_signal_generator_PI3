#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>

#define DISPLAY_CONTROLLER_ID 0x6809U
#define DISPLAY_WIDTH         320U
#define DISPLAY_HEIGHT        240U
// 1: tela virada 180 graus (rotacao 1 do mcufriend). 0: rotacao 3 anterior.
#define DISPLAY_UPSIDE_DOWN   1U

void display_init(void);
/* Pixels in native RGB565 order, one contiguous rectangle. */
void display_write_rgb565(int16_t x, int16_t y, int16_t width, int16_t height,
                          const uint16_t *pixels);

#include <stdbool.h>

void display_wait_us(uint32_t microseconds);
bool display_cycle_counter_running(void);
void display_prepare_touch(void);
void display_restore_after_touch(void);

#endif
