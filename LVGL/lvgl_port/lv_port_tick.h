/**
 * @file lv_port_tick.h
 *
 * Wires LVGL's tick source to HAL_GetTick() (SysTick-driven, 1 kHz).
 */

#ifndef LV_PORT_TICK_H
#define LV_PORT_TICK_H

#ifdef __cplusplus
extern "C" {
#endif

void lv_port_tick_init(void);

#ifdef __cplusplus
}
#endif

#endif /* LV_PORT_TICK_H */
