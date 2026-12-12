#include "lvgl_port.h"

#include "display.h"
#include "touch.h"
#include "lvgl.h"

#define DRAW_BUFFER_LINES 24U

/* RGB565: 320 * 24 * 2 = 15360 bytes. CPU transfers are synchronous. */
static uint16_t draw_buffer[DISPLAY_WIDTH * DRAW_BUFFER_LINES]
    __attribute__((aligned(4)));

static void flush_display(lv_display_t *display, const lv_area_t *area,
                          uint8_t *pixels)
{
    display_write_rgb565(area->x1, area->y1,
                        area->x2 - area->x1 + 1,
                        area->y2 - area->y1 + 1,
                        (const uint16_t *)pixels);
    /* Only release the buffer after the last byte has reached the LCD. */
    lv_display_flush_ready(display);
}

static void read_touch(lv_indev_t *device, lv_indev_data_t *data)
{
    static lv_point_t last_point;
    touch_point_t point;
    (void)device;

    if (touch_read(&point)) {
        last_point.x = point.x;
        last_point.y = point.y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
    data->point = last_point;
}

bool lvgl_port_init(void)
{
    lv_display_t *display = lv_display_create(DISPLAY_WIDTH, DISPLAY_HEIGHT);
    if (display == NULL) return false;

    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, draw_buffer, NULL, sizeof(draw_buffer),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush_display);

    lv_indev_t *touch = lv_indev_create();
    if (touch == NULL) return false;
    lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_display(touch, display);
    lv_indev_set_read_cb(touch, read_touch);
    lv_timer_set_period(lv_indev_get_read_timer(touch), 10U);
    return true;
}
