/**
 * @file tp_reset.c
 * @brief Implementation of two-stage touch IC RST pulse helpers.
 */
#include "tp_reset.h"
#include "gt9xxx.h"
#include "ft5206.h"

/* Tick (ms) when RST was released; 0 means tp_reset_pulse_begin not yet called. */
static volatile uint32_t g_tp_rst_release_tick = 0;

/* Settle time after RST release before the IC is ready to talk on I2C.
 * Conservative value covering both GT9XXX (was HAL_Delay(100) inline) and
 * FT5206 (was HAL_Delay(50)); take the max. */
#define TP_RST_SETTLE_MS  100u

void tp_reset_pulse_begin(void)
{
    GPIO_InitTypeDef gpio_init = {0};

    /* Enable both RST + INT GPIO clocks (idempotent). */
    GT9XXX_RST_GPIO_CLK_ENABLE();
    GT9XXX_INT_GPIO_CLK_ENABLE();
    FT5206_RST_GPIO_CLK_ENABLE();
    FT5206_INT_GPIO_CLK_ENABLE();

    /* Configure RST as push-pull output. Both macros resolve to the same
     * pin on this board, so the second HAL_GPIO_Init is a no-op rewrite. */
    gpio_init.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio_init.Pull  = GPIO_PULLUP;
    gpio_init.Speed = GPIO_SPEED_FREQ_VERY_HIGH;

    gpio_init.Pin = GT9XXX_RST_GPIO_PIN;
    HAL_GPIO_Init(GT9XXX_RST_GPIO_PORT, &gpio_init);
    gpio_init.Pin = FT5206_RST_GPIO_PIN;
    HAL_GPIO_Init(FT5206_RST_GPIO_PORT, &gpio_init);

    /* Configure INT as input (vendor inits do this too; doing it here
     * lets later init paths skip the GPIO config entirely if they want). */
    gpio_init.Mode = GPIO_MODE_INPUT;
    gpio_init.Pull = GPIO_PULLUP;
    gpio_init.Pin  = GT9XXX_INT_GPIO_PIN;
    HAL_GPIO_Init(GT9XXX_INT_GPIO_PORT, &gpio_init);
    gpio_init.Pin  = FT5206_INT_GPIO_PIN;
    HAL_GPIO_Init(FT5206_INT_GPIO_PORT, &gpio_init);

    /* Pulse RST low for ~10 ms (vendor used HAL_Delay(10) on gt9xxx,
     * HAL_Delay(20) on ft5206; take a conservative 10). */
    GT9XXX_RST(0);
    FT5206_RST(0);
    HAL_Delay(10);
    GT9XXX_RST(1);
    FT5206_RST(1);

    g_tp_rst_release_tick = HAL_GetTick();
    /* Guarantee non-zero (HAL_GetTick() can be 0 immediately at boot). */
    if (g_tp_rst_release_tick == 0) g_tp_rst_release_tick = 1;
}

void tp_reset_pulse_wait(void)
{
    if (g_tp_rst_release_tick == 0) {
        /* tp_reset_pulse_begin was never called — fall back to old behavior
         * so existing code paths still work. Pulse + full settle inline. */
        tp_reset_pulse_begin();
    }

    uint32_t elapsed = HAL_GetTick() - g_tp_rst_release_tick;
    if (elapsed < TP_RST_SETTLE_MS) {
        HAL_Delay(TP_RST_SETTLE_MS - elapsed);
    }
}
