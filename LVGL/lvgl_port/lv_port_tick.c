/**
 * @file lv_port_tick.c
 */

#include "lv_port_tick.h"

#include "main.h"          /* HAL_GetTick prototype via stm32n6xx_hal.h */
#include "lvgl/lvgl.h"

void lv_port_tick_init(void)
{
    /* HAL_GetTick returns ms since boot, matching LVGL's tick contract.
     * Keep CubeMX's default SysTick at 1 kHz — don't reprogram it. */
    lv_tick_set_cb((lv_tick_get_cb_t)HAL_GetTick);
}
