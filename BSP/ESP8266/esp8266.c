#include "esp8266.h"

#include <string.h>

#ifndef ESP8266_AT_EOL
#define ESP8266_AT_EOL "\r\n"
#endif

#define ESP8266_RESET_ASSERT_MS 20U

static UART_HandleTypeDef *s_esp8266_huart;

static void esp8266_write_pin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state)
{
    HAL_GPIO_WritePin(port, pin, state);
}

esp8266_status_t esp8266_init(UART_HandleTypeDef *huart)
{
    if (huart == NULL)
    {
        return ESP8266_INVALID_ARG;
    }

    s_esp8266_huart = huart;

    esp8266_set_boot_mode(ESP8266_BOOT_NORMAL);
    esp8266_enable();

    return esp8266_hard_reset(500U);
}

esp8266_status_t esp8266_set_boot_mode(esp8266_boot_mode_t mode)
{
    switch (mode)
    {
    case ESP8266_BOOT_NORMAL:
        esp8266_write_pin(ESP8266_IO0_GPIO_Port, ESP8266_IO0_Pin, GPIO_PIN_SET);
        esp8266_write_pin(ESP8266_IO2_GPIO_Port, ESP8266_IO2_Pin, GPIO_PIN_SET);
        return ESP8266_OK;

    case ESP8266_BOOT_UART_DOWNLOAD:
        esp8266_write_pin(ESP8266_IO0_GPIO_Port, ESP8266_IO0_Pin, GPIO_PIN_RESET);
        esp8266_write_pin(ESP8266_IO2_GPIO_Port, ESP8266_IO2_Pin, GPIO_PIN_SET);
        return ESP8266_OK;

    default:
        return ESP8266_INVALID_ARG;
    }
}

esp8266_status_t esp8266_hard_reset(uint32_t boot_wait_ms)
{
    esp8266_write_pin(ESP8266_RST_GPIO_Port, ESP8266_RST_Pin, GPIO_PIN_RESET);
    HAL_Delay(ESP8266_RESET_ASSERT_MS);
    esp8266_write_pin(ESP8266_RST_GPIO_Port, ESP8266_RST_Pin, GPIO_PIN_SET);

    if (boot_wait_ms > 0U)
    {
        HAL_Delay(boot_wait_ms);
    }

    return ESP8266_OK;
}

void esp8266_enable(void)
{
    esp8266_write_pin(ESP8266_EN_GPIO_Port, ESP8266_EN_Pin, GPIO_PIN_SET);
}

void esp8266_disable(void)
{
    esp8266_write_pin(ESP8266_EN_GPIO_Port, ESP8266_EN_Pin, GPIO_PIN_RESET);
}

esp8266_status_t esp8266_send_raw(const uint8_t *data, size_t len, uint32_t timeout_ms)
{
    if ((s_esp8266_huart == NULL) || (data == NULL) || (len == 0U))
    {
        return ESP8266_INVALID_ARG;
    }
    if (len > UINT16_MAX)
    {
        return ESP8266_INVALID_ARG;
    }

    if (HAL_UART_Transmit(s_esp8266_huart, data, (uint16_t)len, timeout_ms) != HAL_OK)
    {
        return ESP8266_ERROR;
    }

    return ESP8266_OK;
}

esp8266_status_t esp8266_send_cmd(const char *cmd, uint32_t timeout_ms)
{
    esp8266_status_t status;

    if (cmd == NULL)
    {
        return ESP8266_INVALID_ARG;
    }

    status = esp8266_send_raw((const uint8_t *)cmd, strlen(cmd), timeout_ms);
    if (status != ESP8266_OK)
    {
        return status;
    }

    return esp8266_send_raw((const uint8_t *)ESP8266_AT_EOL, strlen(ESP8266_AT_EOL), timeout_ms);
}

esp8266_status_t esp8266_read(uint8_t *buf, size_t len, size_t *read_len, uint32_t timeout_ms)
{
    uint32_t start;
    size_t count = 0U;

    if ((s_esp8266_huart == NULL) || (buf == NULL) || (len == 0U))
    {
        return ESP8266_INVALID_ARG;
    }

    start = HAL_GetTick();
    while (count < len)
    {
        if (HAL_UART_Receive(s_esp8266_huart, &buf[count], 1U, 1U) == HAL_OK)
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

    return (count > 0U) ? ESP8266_OK : ESP8266_TIMEOUT;
}

esp8266_status_t esp8266_wait_for(const char *needle, uint32_t timeout_ms)
{
    uint32_t start;
    size_t matched = 0U;
    size_t needle_len;
    uint8_t ch;

    if ((s_esp8266_huart == NULL) || (needle == NULL))
    {
        return ESP8266_INVALID_ARG;
    }

    needle_len = strlen(needle);
    if (needle_len == 0U)
    {
        return ESP8266_INVALID_ARG;
    }

    start = HAL_GetTick();
    while ((HAL_GetTick() - start) < timeout_ms)
    {
        if (HAL_UART_Receive(s_esp8266_huart, &ch, 1U, 1U) != HAL_OK)
        {
            continue;
        }

        if ((char)ch == needle[matched])
        {
            matched++;
            if (matched == needle_len)
            {
                return ESP8266_OK;
            }
        }
        else
        {
            matched = ((char)ch == needle[0]) ? 1U : 0U;
        }
    }

    return ESP8266_TIMEOUT;
}

esp8266_status_t esp8266_at_test(uint32_t timeout_ms)
{
    esp8266_status_t status;

    status = esp8266_send_cmd("AT", timeout_ms);
    if (status != ESP8266_OK)
    {
        return status;
    }

    return esp8266_wait_for("OK", timeout_ms);
}
