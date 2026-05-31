/**
 * @file lv_port_indev.h
 *
 * Project's LVGL input port. Wires the Alientek tp_dev touchscreen abstraction
 * to LVGL as a pointer-type input device. See lv_port_indev.c.
 */
#ifndef LV_PORT_INDEV_H
#define LV_PORT_INDEV_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"

/* Initialize the LVGL input device. Call after lv_init(). Internally calls
 * tp_init() to bring up the touch IC over I2C. */
void lv_port_indev_init(void);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /* LV_PORT_INDEV_H */
