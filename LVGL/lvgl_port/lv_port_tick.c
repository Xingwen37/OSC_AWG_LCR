/**
 * @file lv_port_tick.c
 *
 * LVGL tick source driven by TIM3 interrupt (1 kHz).
 * Decouples LVGL timing from HAL_GetTick/SysTick, allowing independent
 * tick rates if needed in the future.
 */

#include "lv_port_tick.h"

#include "tim.h"           /* htim3, MX_TIM3_Init() */
#include "lvgl/lvgl.h"

static volatile uint32_t lv_tick_counter = 0;

/**
 * @brief  Get current LVGL tick value (called by LVGL core).
 * @return Tick count in milliseconds.
 */
static uint32_t lv_port_tick_get(void)
{
    return lv_tick_counter;
}

/**
 * @brief  Increment LVGL tick — call from TIM3 period elapsed callback.
 */
void lv_port_tick_inc(void)
{
    lv_tick_counter++;
}

/**
 * @brief  Initialize LVGL tick source using TIM3.
 *         TIM3 must be configured for 1 kHz interrupt in CubeMX.
 */
void lv_port_tick_init(void)
{
    lv_tick_set_cb(lv_port_tick_get);

    /* Start TIM3 in interrupt mode — HAL_TIM_PeriodElapsedCallback will fire. */
    HAL_TIM_Base_Start_IT(&htim3);
}
