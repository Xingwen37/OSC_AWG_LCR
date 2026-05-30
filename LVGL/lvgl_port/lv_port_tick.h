/**
 * @file lv_port_tick.h
 *
 * LVGL tick source driven by TIM3 (1 kHz interrupt).
 */

#ifndef LV_PORT_TICK_H
#define LV_PORT_TICK_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Initialize LVGL tick source and start TIM3.
 */
void lv_port_tick_init(void);

/**
 * @brief  Increment LVGL tick counter — call from TIM3 ISR callback.
 */
void lv_port_tick_inc(void);

#ifdef __cplusplus
}
#endif

#endif /* LV_PORT_TICK_H */
