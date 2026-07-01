#ifndef __ESP8266_H
#define __ESP8266_H

#include "main.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ESP8266_UART_DEFAULT_BAUDRATE 115200U

typedef enum
{
    ESP8266_OK = 0,
    ESP8266_ERROR,
    ESP8266_TIMEOUT,
    ESP8266_INVALID_ARG
} esp8266_status_t;

typedef enum
{
    ESP8266_BOOT_NORMAL = 0,
    ESP8266_BOOT_UART_DOWNLOAD
} esp8266_boot_mode_t;

esp8266_status_t esp8266_init(UART_HandleTypeDef *huart);
esp8266_status_t esp8266_set_boot_mode(esp8266_boot_mode_t mode);
esp8266_status_t esp8266_hard_reset(uint32_t boot_wait_ms);
void esp8266_enable(void);
void esp8266_disable(void);

esp8266_status_t esp8266_send_raw(const uint8_t *data, size_t len, uint32_t timeout_ms);
esp8266_status_t esp8266_send_cmd(const char *cmd, uint32_t timeout_ms);
esp8266_status_t esp8266_read(uint8_t *buf, size_t len, size_t *read_len, uint32_t timeout_ms);
esp8266_status_t esp8266_wait_for(const char *needle, uint32_t timeout_ms);
esp8266_status_t esp8266_at_test(uint32_t timeout_ms);

#ifdef __cplusplus
}
#endif

#endif
