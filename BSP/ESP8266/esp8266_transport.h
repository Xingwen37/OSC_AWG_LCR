#ifndef __ESP8266_TRANSPORT_H
#define __ESP8266_TRANSPORT_H

#include "main.h"
#include "esp8266.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef ESP8266_TRANSPORT_RX_RING_SIZE
#define ESP8266_TRANSPORT_RX_RING_SIZE 4096U
#define ESP8266_TRANSPORT_DMA_RX_SIZE  512U
#endif

esp8266_status_t esp8266_transport_init(UART_HandleTypeDef *huart);
esp8266_status_t esp8266_transport_start_rx(void);
esp8266_status_t esp8266_transport_send_raw(const uint8_t *data, size_t len, uint32_t timeout_ms);
esp8266_status_t esp8266_transport_send_cmd(const char *cmd, uint32_t timeout_ms);
int esp8266_transport_read_byte(uint8_t *byte);
void esp8266_transport_discard_rx(void);
void esp8266_transport_poll_rx_events(void);

void esp8266_transport_uart_rx_event(UART_HandleTypeDef *huart, uint16_t position);
void esp8266_transport_uart_error(UART_HandleTypeDef *huart);

extern volatile uint32_t g_esp8266_transport_rx_bytes;
extern volatile uint32_t g_esp8266_transport_rx_overflow_count;
extern volatile uint32_t g_esp8266_transport_uart_error_count;
extern volatile uint32_t g_esp8266_transport_dma_event_count;
extern volatile uint16_t g_esp8266_transport_dma_last_position;
extern volatile uint32_t g_esp8266_transport_dma_last_event;

#ifdef __cplusplus
}
#endif

#endif /* __ESP8266_TRANSPORT_H */
