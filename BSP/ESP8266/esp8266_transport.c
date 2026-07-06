#include "esp8266_transport.h"
#include "gpdma.h"

#include <string.h>

#ifndef ESP8266_AT_EOL
#define ESP8266_AT_EOL "\r\n"
#endif

volatile uint32_t g_esp8266_transport_rx_bytes;
volatile uint32_t g_esp8266_transport_rx_overflow_count;
volatile uint32_t g_esp8266_transport_uart_error_count;
volatile uint32_t g_esp8266_transport_dma_event_count;
volatile uint16_t g_esp8266_transport_dma_last_position;
volatile uint32_t g_esp8266_transport_dma_last_event;

static UART_HandleTypeDef *s_huart;
static volatile uint16_t s_rx_head;
static volatile uint16_t s_rx_tail;
static uint8_t s_rx_ring[ESP8266_TRANSPORT_RX_RING_SIZE];
static GPDMA_BUFFER uint8_t s_dma_rx[ESP8266_TRANSPORT_DMA_RX_SIZE];
static volatile uint16_t s_dma_rx_position;
static volatile uint8_t s_dma_full_reported;

static uint16_t ring_next(uint16_t index)
{
    index++;
    if (index >= (uint16_t)ESP8266_TRANSPORT_RX_RING_SIZE)
    {
        index = 0U;
    }
    return index;
}

static void uart_flush_rx_state(void)
{
    if (s_huart == NULL)
    {
        return;
    }

    __HAL_UART_SEND_REQ(s_huart, UART_RXDATA_FLUSH_REQUEST);
    __HAL_UART_CLEAR_FLAG(s_huart,
                          UART_CLEAR_PEF | UART_CLEAR_FEF | UART_CLEAR_NEF |
                          UART_CLEAR_OREF | UART_CLEAR_IDLEF | UART_CLEAR_RTOF);
    s_huart->ErrorCode = HAL_UART_ERROR_NONE;
}

esp8266_status_t esp8266_transport_init(UART_HandleTypeDef *huart)
{
    if (huart == NULL)
    {
        return ESP8266_INVALID_ARG;
    }

    s_huart = huart;
    s_rx_head = 0U;
    s_rx_tail = 0U;
    s_dma_rx_position = 0U;
    s_dma_full_reported = 0U;
    g_esp8266_transport_rx_bytes = 0U;
    g_esp8266_transport_rx_overflow_count = 0U;
    g_esp8266_transport_uart_error_count = 0U;
    g_esp8266_transport_dma_event_count = 0U;
    g_esp8266_transport_dma_last_position = 0U;
    g_esp8266_transport_dma_last_event = 0U;
    return ESP8266_OK;
}

esp8266_status_t esp8266_transport_start_rx(void)
{
    if (s_huart == NULL)
    {
        return ESP8266_INVALID_ARG;
    }

    gpdma_prepare_rx_buffer(s_dma_rx, sizeof(s_dma_rx));
    uart_flush_rx_state();
    if (HAL_UARTEx_ReceiveToIdle_DMA(s_huart, s_dma_rx, sizeof(s_dma_rx)) != HAL_OK)
    {
        return ESP8266_ERROR;
    }

    return ESP8266_OK;
}

esp8266_status_t esp8266_transport_send_raw(const uint8_t *data, size_t len, uint32_t timeout_ms)
{
    if ((s_huart == NULL) || (data == NULL) || (len == 0U) || (len > UINT16_MAX))
    {
        return ESP8266_INVALID_ARG;
    }

    if (HAL_UART_Transmit(s_huart, data, (uint16_t)len, timeout_ms) != HAL_OK)
    {
        return ESP8266_ERROR;
    }

    return ESP8266_OK;
}

esp8266_status_t esp8266_transport_send_cmd(const char *cmd, uint32_t timeout_ms)
{
    esp8266_status_t status;

    if (cmd == NULL)
    {
        return ESP8266_INVALID_ARG;
    }

    status = esp8266_transport_send_raw((const uint8_t *)cmd, strlen(cmd), timeout_ms);
    if (status != ESP8266_OK)
    {
        return status;
    }

    return esp8266_transport_send_raw((const uint8_t *)ESP8266_AT_EOL,
                                      strlen(ESP8266_AT_EOL),
                                      timeout_ms);
}

int esp8266_transport_read_byte(uint8_t *byte)
{
    uint16_t tail;

    if (byte == NULL)
    {
        return 0;
    }

    tail = s_rx_tail;
    if (tail == s_rx_head)
    {
        return 0;
    }

    *byte = s_rx_ring[tail];
    s_rx_tail = ring_next(tail);
    return 1;
}

void esp8266_transport_discard_rx(void)
{
    s_rx_tail = s_rx_head;
}

void esp8266_transport_poll_rx_events(void)
{
    if (s_huart == NULL)
    {
        return;
    }

    /*
     * On this board the USART2/GPDMA RX transfer can advance even when the
     * HAL receive-to-idle callback is not delivered promptly.  Pump the HAL
     * handlers from the service thread so short ESP8266 AT replies are moved
     * from the DMA buffer into the software ring.
     */
    HAL_UART_IRQHandler(s_huart);
    if (s_huart->hdmarx != NULL)
    {
        HAL_DMA_IRQHandler(s_huart->hdmarx);
    }
}

static void ring_push(uint8_t byte)
{
    uint16_t next;

    next = ring_next(s_rx_head);
    if (next == s_rx_tail)
    {
        g_esp8266_transport_rx_overflow_count++;
    }
    else
    {
        s_rx_ring[s_rx_head] = byte;
        s_rx_head = next;
        g_esp8266_transport_rx_bytes++;
    }
}

void esp8266_transport_uart_rx_event(UART_HandleTypeDef *huart, uint16_t position)
{
    uint16_t start;
    HAL_UART_RxEventTypeTypeDef event_type;

    if ((s_huart == NULL) || (huart != s_huart) ||
        (position > ESP8266_TRANSPORT_DMA_RX_SIZE))
    {
        return;
    }

    event_type = HAL_UARTEx_GetRxEventType(huart);
    g_esp8266_transport_dma_event_count++;
    g_esp8266_transport_dma_last_position = position;
    g_esp8266_transport_dma_last_event = (uint32_t)event_type;
    start = s_dma_rx_position;

    /*
     * HAL may report IDLE at Size immediately after a TC callback.  Do not
     * drop the first IDLE-at-end event, because it can also be the only
     * notification for a full circular DMA buffer.
     */
    if ((event_type == HAL_UART_RXEVENT_IDLE) &&
        (position == ESP8266_TRANSPORT_DMA_RX_SIZE) && (start == 0U) &&
        (s_dma_full_reported != 0U))
    {
        s_dma_full_reported = 0U;
        return;
    }
    s_dma_full_reported = 0U;

    gpdma_complete_rx_buffer(s_dma_rx, sizeof(s_dma_rx));
    if (position >= start)
    {
        for (uint16_t i = start; i < position; i++)
        {
            ring_push(s_dma_rx[i]);
        }
    }
    else
    {
        for (uint16_t i = start; i < ESP8266_TRANSPORT_DMA_RX_SIZE; i++)
        {
            ring_push(s_dma_rx[i]);
        }
        for (uint16_t i = 0U; i < position; i++)
        {
            ring_push(s_dma_rx[i]);
        }
    }

    s_dma_rx_position = (position == ESP8266_TRANSPORT_DMA_RX_SIZE) ? 0U : position;
    if ((event_type == HAL_UART_RXEVENT_TC) &&
        (position == ESP8266_TRANSPORT_DMA_RX_SIZE))
    {
        s_dma_full_reported = 1U;
    }
}

void esp8266_transport_uart_error(UART_HandleTypeDef *huart)
{
    if ((s_huart == NULL) || (huart != s_huart))
    {
        return;
    }

    g_esp8266_transport_uart_error_count++;
    s_dma_rx_position = 0U;
    s_dma_full_reported = 0U;
    uart_flush_rx_state();
    (void)HAL_UARTEx_ReceiveToIdle_DMA(s_huart, s_dma_rx, sizeof(s_dma_rx));
}
