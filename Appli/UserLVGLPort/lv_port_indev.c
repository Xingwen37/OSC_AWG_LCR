/**
 * @file lv_port_indev.c
 *
 * Project's LVGL input device port. Bridges Alientek tp_dev (BSP/TOUCH/touch.c)
 * to LVGL as a single pointer-type input. tp_dev.scan() is dispatched at
 * runtime to gt9xxx_scan / ft5206_scan / resistive scan based on panel ID.
 */
#include "lv_port_indev.h"
#include "lvgl.h"
#include "./TOUCH/touch.h"
#include "./RGBLCD/rgblcd.h"

static void touchpad_init(void);
static void touchpad_read(lv_indev_t * indev, lv_indev_data_t * data);
static bool touchpad_is_pressed(void);

lv_indev_t * indev_touchpad;

volatile uint32_t g_touch_read_count;
volatile uint32_t g_touch_pressed;
volatile uint32_t g_touch_last_x;
volatile uint32_t g_touch_last_y;
volatile uint32_t g_touch_last_sta;

void lv_port_indev_init(void)
{
    /* Bring up the touch IC. tp_init dispatches by rgblcddev.id detected
     * earlier in rgblcd_init. */
    touchpad_init();

    /* Register a pointer-type input device. */
    indev_touchpad = lv_indev_create();
    lv_indev_set_type(indev_touchpad, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev_touchpad, touchpad_read);
}

static void touchpad_init(void)
{
    tp_init();
}

static void touchpad_read(lv_indev_t * indev_drv, lv_indev_data_t * data)
{
    static lv_coord_t last_x = 0;
    static lv_coord_t last_y = 0;
    (void)indev_drv;

    g_touch_read_count++;
    if (touchpad_is_pressed()) {
        last_x = tp_dev.x[0];
        last_y = tp_dev.y[0];
        data->point.x = last_x;
        data->point.y = last_y;
        data->state   = LV_INDEV_STATE_PR;
        g_touch_pressed = 1;
    } else {
        data->point.x = last_x;
        data->point.y = last_y;
        data->state   = LV_INDEV_STATE_REL;
        g_touch_pressed = 0;
    }

    g_touch_last_x = (uint32_t)last_x;
    g_touch_last_y = (uint32_t)last_y;
    g_touch_last_sta = tp_dev.sta;
}

static bool touchpad_is_pressed(void)
{
    tp_dev.scan(0);
    return (tp_dev.sta & TP_PRES_DOWN) != 0;
}
