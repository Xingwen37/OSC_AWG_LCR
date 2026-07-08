#include "aiwb2.h"

#include <string.h>

#ifndef AIWB2_AT_EOL
#define AIWB2_AT_EOL "\r\n"
#endif

#define AIWB2_RESET_ASSERT_MS 200U
#define AIWB2_POWER_CYCLE_MS 1000U
#define AIWB2_ENABLE_SETTLE_MS 500U

static UART_HandleTypeDef *s_aiwb2_huart;

volatile uint32_t g_aiwb2_dbg_en;
volatile uint32_t g_aiwb2_dbg_rst;
volatile uint32_t g_aiwb2_dbg_io0;
volatile uint32_t g_aiwb2_dbg_io2;

static void aiwb2_write_pin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state)
{
    HAL_GPIO_WritePin(port, pin, state);
}

void aiwb2_sample_pins(void)
{
    g_aiwb2_dbg_en = (HAL_GPIO_ReadPin(AIWB2_EN_GPIO_Port, AIWB2_EN_Pin) == GPIO_PIN_SET) ? 1U : 0U;
    g_aiwb2_dbg_rst = (HAL_GPIO_ReadPin(AIWB2_RST_GPIO_Port, AIWB2_RST_Pin) == GPIO_PIN_SET) ? 1U : 0U;
    g_aiwb2_dbg_io0 = (HAL_GPIO_ReadPin(AIWB2_IO0_GPIO_Port, AIWB2_IO0_Pin) == GPIO_PIN_SET) ? 1U : 0U;
    g_aiwb2_dbg_io2 = (HAL_GPIO_ReadPin(AIWB2_IO2_GPIO_Port, AIWB2_IO2_Pin) == GPIO_PIN_SET) ? 1U : 0U;
}

aiwb2_status_t aiwb2_init(UART_HandleTypeDef *huart)
{
    if (huart == NULL)
    {
        return AIWB2_INVALID_ARG;
    }

    s_aiwb2_huart = huart;

    aiwb2_write_pin(AIWB2_RST_GPIO_Port, AIWB2_RST_Pin, GPIO_PIN_RESET);
    aiwb2_set_boot_mode(AIWB2_BOOT_NORMAL);
    aiwb2_disable();
    HAL_Delay(AIWB2_POWER_CYCLE_MS);
    aiwb2_enable();
    HAL_Delay(AIWB2_ENABLE_SETTLE_MS);

    aiwb2_status_t status = aiwb2_hard_reset(AIWB2_BOOT_WAIT_MS);
    aiwb2_sample_pins();
    return status;
}

aiwb2_status_t aiwb2_set_boot_mode(aiwb2_boot_mode_t mode)
{
    switch (mode)
    {
    case AIWB2_BOOT_NORMAL:
        aiwb2_write_pin(AIWB2_IO0_GPIO_Port, AIWB2_IO0_Pin, GPIO_PIN_SET);
        aiwb2_write_pin(AIWB2_IO2_GPIO_Port, AIWB2_IO2_Pin, GPIO_PIN_SET);
        aiwb2_sample_pins();
        return AIWB2_OK;

    case AIWB2_BOOT_UART_DOWNLOAD:
        aiwb2_write_pin(AIWB2_IO0_GPIO_Port, AIWB2_IO0_Pin, GPIO_PIN_RESET);
        aiwb2_write_pin(AIWB2_IO2_GPIO_Port, AIWB2_IO2_Pin, GPIO_PIN_SET);
        aiwb2_sample_pins();
        return AIWB2_OK;

    default:
        return AIWB2_INVALID_ARG;
    }
}

aiwb2_status_t aiwb2_hard_reset(uint32_t boot_wait_ms)
{
    aiwb2_write_pin(AIWB2_RST_GPIO_Port, AIWB2_RST_Pin, GPIO_PIN_RESET);
    HAL_Delay(AIWB2_RESET_ASSERT_MS);
    aiwb2_write_pin(AIWB2_RST_GPIO_Port, AIWB2_RST_Pin, GPIO_PIN_SET);
    aiwb2_sample_pins();

    if (boot_wait_ms > 0U)
    {
        HAL_Delay(boot_wait_ms);
    }

    return AIWB2_OK;
}

void aiwb2_enable(void)
{
    aiwb2_write_pin(AIWB2_EN_GPIO_Port, AIWB2_EN_Pin, GPIO_PIN_SET);
    aiwb2_sample_pins();
}

void aiwb2_disable(void)
{
    aiwb2_write_pin(AIWB2_EN_GPIO_Port, AIWB2_EN_Pin, GPIO_PIN_RESET);
    aiwb2_sample_pins();
}

void aiwb2_release_reset(void)
{
    aiwb2_write_pin(AIWB2_RST_GPIO_Port, AIWB2_RST_Pin, GPIO_PIN_SET);
    aiwb2_sample_pins();
}

aiwb2_status_t aiwb2_send_raw(const uint8_t *data, size_t len, uint32_t timeout_ms)
{
    if ((s_aiwb2_huart == NULL) || (data == NULL) || (len == 0U))
    {
        return AIWB2_INVALID_ARG;
    }
    if (len > UINT16_MAX)
    {
        return AIWB2_INVALID_ARG;
    }

    if (HAL_UART_Transmit(s_aiwb2_huart, data, (uint16_t)len, timeout_ms) != HAL_OK)
    {
        return AIWB2_ERROR;
    }

    return AIWB2_OK;
}

aiwb2_status_t aiwb2_send_cmd(const char *cmd, uint32_t timeout_ms)
{
    aiwb2_status_t status;

    if (cmd == NULL)
    {
        return AIWB2_INVALID_ARG;
    }

    status = aiwb2_send_raw((const uint8_t *)cmd, strlen(cmd), timeout_ms);
    if (status != AIWB2_OK)
    {
        return status;
    }

    return aiwb2_send_raw((const uint8_t *)AIWB2_AT_EOL, strlen(AIWB2_AT_EOL), timeout_ms);
}

aiwb2_status_t aiwb2_read(uint8_t *buf, size_t len, size_t *read_len, uint32_t timeout_ms)
{
    uint32_t start;
    size_t count = 0U;

    if ((s_aiwb2_huart == NULL) || (buf == NULL) || (len == 0U))
    {
        return AIWB2_INVALID_ARG;
    }

    start = HAL_GetTick();
    while (count < len)
    {
        if (HAL_UART_Receive(s_aiwb2_huart, &buf[count], 1U, 1U) == HAL_OK)
        {
            count++;
            continue;
        }

        if ((HAL_GetTick() - start) >= timeout_ms)
        {
            break;
        }
    }

    if (read_len != NULL)
    {
        *read_len = count;
    }

    return (count > 0U) ? AIWB2_OK : AIWB2_TIMEOUT;
}

aiwb2_status_t aiwb2_wait_for(const char *needle, uint32_t timeout_ms)
{
    uint32_t start;
    size_t matched = 0U;
    size_t needle_len;
    uint8_t ch;

    if ((s_aiwb2_huart == NULL) || (needle == NULL))
    {
        return AIWB2_INVALID_ARG;
    }

    needle_len = strlen(needle);
    if (needle_len == 0U)
    {
        return AIWB2_INVALID_ARG;
    }

    start = HAL_GetTick();
    while ((HAL_GetTick() - start) < timeout_ms)
    {
        if (HAL_UART_Receive(s_aiwb2_huart, &ch, 1U, 1U) != HAL_OK)
        {
            continue;
        }

        if ((char)ch == needle[matched])
        {
            matched++;
            if (matched == needle_len)
            {
                return AIWB2_OK;
            }
        }
        else
        {
            matched = ((char)ch == needle[0]) ? 1U : 0U;
        }
    }

    return AIWB2_TIMEOUT;
}

aiwb2_status_t aiwb2_at_test(uint32_t timeout_ms)
{
    aiwb2_status_t status;

    status = aiwb2_send_cmd("AT", timeout_ms);
    if (status != AIWB2_OK)
    {
        return status;
    }

    return aiwb2_wait_for("OK", timeout_ms);
}
