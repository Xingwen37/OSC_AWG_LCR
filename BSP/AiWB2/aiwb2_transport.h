#ifndef __AIWB2_TRANSPORT_H
#define __AIWB2_TRANSPORT_H

#include "main.h"
#include "aiwb2.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef AIWB2_TRANSPORT_RX_RING_SIZE
#define AIWB2_TRANSPORT_RX_RING_SIZE 4096U
#define AIWB2_TRANSPORT_DMA_RX_SIZE  512U
#endif

aiwb2_status_t aiwb2_transport_init(UART_HandleTypeDef *huart);
aiwb2_status_t aiwb2_transport_start_rx(void);
aiwb2_status_t aiwb2_transport_send_raw(const uint8_t *data, size_t len, uint32_t timeout_ms);
aiwb2_status_t aiwb2_transport_send_cmd(const char *cmd, uint32_t timeout_ms);
int aiwb2_transport_read_byte(uint8_t *byte);
void aiwb2_transport_discard_rx(void);
void aiwb2_transport_poll_rx_events(void);

void aiwb2_transport_uart_rx_event(UART_HandleTypeDef *huart, uint16_t position);
void aiwb2_transport_uart_error(UART_HandleTypeDef *huart);

extern volatile uint32_t g_aiwb2_transport_rx_bytes;
extern volatile uint32_t g_aiwb2_transport_rx_overflow_count;
extern volatile uint32_t g_aiwb2_transport_uart_error_count;
extern volatile uint32_t g_aiwb2_transport_dma_event_count;
extern volatile uint16_t g_aiwb2_transport_dma_last_position;
extern volatile uint32_t g_aiwb2_transport_dma_last_event;

#ifdef __cplusplus
}
#endif

#endif /* __AIWB2_TRANSPORT_H */
