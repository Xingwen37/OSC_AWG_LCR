#include "lua_time.h"

#include "stm32n6xx_hal.h"
#include "tim.h"

#define LUA_TIME_TIM4_APB1_HZ        100000000U
#define LUA_TIME_TIM4_COUNTER_HZ     1000000U
#define LUA_TIME_TIM4_PERIOD_TICKS   1000U

static uint8_t s_lua_time_started;
static volatile uint32_t s_lua_time_ms;

void lua_time_init(void)
{
    if (s_lua_time_started != 0U) {
        return;
    }

    /*
     * TIM4 is reserved for Lua runtime timing. CubeMX clock tree sets APB1 to
     * 100 MHz on this board:
     * PSC=100-1 produces a 1 MHz timer counter, ARR=1000-1 produces a 1 ms
     * update interrupt.
     */
    uint32_t prescaler = (LUA_TIME_TIM4_APB1_HZ / LUA_TIME_TIM4_COUNTER_HZ) - 1U;

    (void)HAL_TIM_Base_Stop_IT(&htim4);
    htim4.Init.Prescaler = prescaler;
    htim4.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim4.Init.Period = LUA_TIME_TIM4_PERIOD_TICKS - 1U;
    htim4.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(&htim4) != HAL_OK) {
        return;
    }
    s_lua_time_ms = 0U;
    __HAL_TIM_SET_COUNTER(&htim4, 0U);
    __HAL_TIM_CLEAR_FLAG(&htim4, TIM_FLAG_UPDATE);
    if (HAL_TIM_Base_Start_IT(&htim4) != HAL_OK) {
        return;
    }

    s_lua_time_started = 1U;
}

uint32_t lua_time_ms(void)
{
    if (s_lua_time_started == 0U) {
        return HAL_GetTick();
    }

    return s_lua_time_ms;
}

void lua_time_tim4_period_elapsed_from_isr(void)
{
    s_lua_time_ms++;
}
