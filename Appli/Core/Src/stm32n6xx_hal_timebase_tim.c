#include "stm32n6xx_hal.h"
#include "stm32n6xx_hal_tim.h"

TIM_HandleTypeDef htim7;

HAL_StatusTypeDef HAL_InitTick(uint32_t TickPriority)
{
    RCC_ClkInitTypeDef clkconfig;
    uint32_t uwTimclock;
    uint32_t uwPrescalerValue;

    HAL_NVIC_SetPriority(TIM7_IRQn, TickPriority, 0);
    HAL_NVIC_EnableIRQ(TIM7_IRQn);

    __HAL_RCC_TIM7_CLK_ENABLE();

    HAL_RCC_GetClockConfig(&clkconfig);
    (void)clkconfig;

    uwTimclock = HAL_RCC_GetPCLK1Freq();
    uwPrescalerValue = (uint32_t)((uwTimclock / 1000000U) - 1U);

    htim7.Instance = TIM7;
    htim7.Init.Period = (1000000U / 1000U) - 1U;
    htim7.Init.Prescaler = uwPrescalerValue;
    htim7.Init.ClockDivision = 0;
    htim7.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim7.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

    if (HAL_TIM_Base_Init(&htim7) == HAL_OK)
    {
        return HAL_TIM_Base_Start_IT(&htim7);
    }

    return HAL_ERROR;
}

void HAL_SuspendTick(void)
{
    __HAL_TIM_DISABLE_IT(&htim7, TIM_IT_UPDATE);
}

void HAL_ResumeTick(void)
{
    __HAL_TIM_ENABLE_IT(&htim7, TIM_IT_UPDATE);
}
