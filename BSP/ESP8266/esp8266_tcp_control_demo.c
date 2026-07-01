#include "esp8266_tcp_control_demo.h"

#include "bridge/ui_backend_cmd.h"
#include "bridge/ui_backend_data.h"
#include "common/ui_awg_meta.h"
#include "esp8266_at_parser.h"
#include "esp8266_transport.h"
#include "tx_api.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ESP8266_TCP_CONTROL_CMD_MAX       160U
#define ESP8266_TCP_CONTROL_RX_LINE_MAX   192U
#define ESP8266_TCP_CONTROL_TX_QUEUE_DEPTH 8U
#define ESP8266_TCP_CONTROL_TX_MAX        160U

#ifndef ESP8266_UART_BAUDRATE
#define ESP8266_UART_BAUDRATE 460800U
#endif

typedef struct
{
    uint8_t used;
    uint32_t link_id;
    char data[ESP8266_TCP_CONTROL_TX_MAX];
} tcp_tx_item_t;

volatile uint32_t g_esp8266_tcp_control_ready;
volatile uint32_t g_esp8266_tcp_control_loop_running;
volatile uint32_t g_esp8266_tcp_control_rx_count;
volatile uint32_t g_esp8266_tcp_control_tx_count;
volatile uint32_t g_esp8266_tcp_control_bad_cmd_count;
volatile uint32_t g_esp8266_tcp_control_parse_error_count;
volatile uint32_t g_esp8266_tcp_control_mode;
volatile uint32_t g_esp8266_tcp_control_connection_state;
volatile uint32_t g_esp8266_tcp_control_rx_overflow_count;
volatile uint32_t g_esp8266_tcp_control_tx_queue_full_count;
volatile uint32_t g_esp8266_tcp_control_uart_error_count;
volatile uint32_t g_esp8266_tcp_control_latency_last_ms;
volatile uint32_t g_esp8266_tcp_control_latency_max_ms;
volatile uint32_t g_esp8266_tcp_control_uart_baudrate;
volatile esp8266_status_t g_esp8266_tcp_control_baud_switch_status;

volatile esp8266_status_t g_esp8266_tcp_control_init_status;
volatile esp8266_status_t g_esp8266_tcp_control_at_status;
volatile esp8266_status_t g_esp8266_tcp_control_cwmode_status;
volatile esp8266_status_t g_esp8266_tcp_control_cwsap_status;
volatile esp8266_status_t g_esp8266_tcp_control_cwjap_status;
volatile esp8266_status_t g_esp8266_tcp_control_cipmux_status;
volatile esp8266_status_t g_esp8266_tcp_control_cipserver_status;
volatile esp8266_status_t g_esp8266_tcp_control_cifsr_status;
volatile esp8266_status_t g_esp8266_tcp_control_last_send_status;

volatile int32_t g_esp8266_tcp_control_last_link_id;
volatile int32_t g_esp8266_tcp_control_active_link_id;
volatile char g_esp8266_tcp_control_last_cmd[ESP8266_TCP_CONTROL_DEMO_PAYLOAD_MAX + 1U];
volatile char g_esp8266_tcp_control_last_response[ESP8266_TCP_CONTROL_DEMO_PAYLOAD_MAX + 1U];
volatile char g_esp8266_tcp_control_last_at_error[ESP8266_TCP_CONTROL_DEMO_PAYLOAD_MAX + 1U];
volatile char g_esp8266_tcp_control_ip_info[160];

static esp8266_at_parser_t s_parser;
static char s_rx_line[ESP8266_TCP_CONTROL_RX_LINE_MAX];
static uint32_t s_rx_line_len;
static tcp_tx_item_t s_tx_queue[ESP8266_TCP_CONTROL_TX_QUEUE_DEPTH];
static uint32_t s_tx_head;
static uint32_t s_tx_tail;
static uint32_t s_pending_close_mask;

static void reset_debug_state(void)
{
    g_esp8266_tcp_control_ready = 0U;
    g_esp8266_tcp_control_loop_running = 0U;
    g_esp8266_tcp_control_rx_count = 0U;
    g_esp8266_tcp_control_tx_count = 0U;
    g_esp8266_tcp_control_bad_cmd_count = 0U;
    g_esp8266_tcp_control_parse_error_count = 0U;
    g_esp8266_tcp_control_mode = ESP8266_TCP_TEST_MODE;
    g_esp8266_tcp_control_connection_state = 0U;
    g_esp8266_tcp_control_rx_overflow_count = 0U;
    g_esp8266_tcp_control_tx_queue_full_count = 0U;
    g_esp8266_tcp_control_uart_error_count = 0U;
    g_esp8266_tcp_control_latency_last_ms = 0U;
    g_esp8266_tcp_control_latency_max_ms = 0U;
    g_esp8266_tcp_control_uart_baudrate = 0U;
    g_esp8266_tcp_control_baud_switch_status = ESP8266_TIMEOUT;
    g_esp8266_tcp_control_last_send_status = ESP8266_TIMEOUT;
    g_esp8266_tcp_control_last_link_id = -1;
    g_esp8266_tcp_control_active_link_id = -1;
    memset((void *)g_esp8266_tcp_control_last_cmd, 0, sizeof(g_esp8266_tcp_control_last_cmd));
    memset((void *)g_esp8266_tcp_control_last_response, 0, sizeof(g_esp8266_tcp_control_last_response));
    memset((void *)g_esp8266_tcp_control_last_at_error, 0, sizeof(g_esp8266_tcp_control_last_at_error));
    memset((void *)g_esp8266_tcp_control_ip_info, 0, sizeof(g_esp8266_tcp_control_ip_info));

    esp8266_at_parser_init(&s_parser);
    memset(s_rx_line, 0, sizeof(s_rx_line));
    s_rx_line_len = 0U;
    memset(s_tx_queue, 0, sizeof(s_tx_queue));
    s_tx_head = 0U;
    s_tx_tail = 0U;
    s_pending_close_mask = 0U;
}

static char *trim_line(char *line)
{
    char *end;

    while ((*line == ' ') || (*line == '\t') || (*line == '\r') || (*line == '\n'))
    {
        line++;
    }

    end = line + strlen(line);
    while (end > line)
    {
        char ch = end[-1];
        if ((ch != ' ') && (ch != '\t') && (ch != '\r') && (ch != '\n'))
        {
            break;
        }
        end--;
    }
    *end = '\0';
    return line;
}

static bool parse_bool_value(const char *text, uint32_t *value)
{
    if ((text[0] == '0' || text[0] == '1') && text[1] == '\0')
    {
        *value = (uint32_t)(text[0] - '0');
        return true;
    }
    return false;
}

static bool parse_float_value(const char *text, float *value)
{
    char *end;
    float parsed;

    if ((text == NULL) || (*text == '\0'))
    {
        return false;
    }

    parsed = strtof(text, &end);
    if (end == text)
    {
        return false;
    }
    while ((*end == ' ') || (*end == '\t') || (*end == '\r') || (*end == '\n'))
    {
        end++;
    }
    if (*end != '\0')
    {
        return false;
    }

    *value = parsed;
    return true;
}

static void ack_demo_cmd(ui_backend_domain_t domain,
                         ui_backend_cmd_type_t type,
                         ui_channel_t channel,
                         uint16_t param_id,
                         float value_f32,
                         int32_t value_i32,
                         uint32_t value_u32)
{
    uint32_t seq = 0U;
    ui_backend_result_t result = ui_backend_cmd_submit_value_tracked(domain, type, channel,
                                                                     param_id, value_f32,
                                                                     value_i32, value_u32,
                                                                     &seq);
    if ((result == UI_BACKEND_OK) && (seq != 0U))
    {
        (void)ui_backend_cmd_ack(seq, value_f32, 0);
    }
}

static bool handle_set_bool(const char *value_text,
                            void (*setter)(bool),
                            ui_backend_domain_t domain,
                            ui_backend_cmd_type_t type,
                            char *response,
                            size_t response_size)
{
    uint32_t value = 0U;
    if (!parse_bool_value(value_text, &value))
    {
        return false;
    }

    setter(value != 0U);
    ack_demo_cmd(domain, type, UI_CH_NONE, 0U, (float)value, (int32_t)value, value);
    snprintf(response, response_size, "OK VALUE=%lu\n", (unsigned long)value);
    return true;
}

static bool process_command(char *cmd, char *response, size_t response_size)
{
    float value = 0.0f;
    uint32_t bool_value = 0U;

    if (strcmp(cmd, "PING") == 0)
    {
        snprintf(response, response_size, "OK PONG\n");
        return true;
    }

    if (strcmp(cmd, "STATUS") == 0)
    {
        snprintf(response, response_size,
                 "OK READY=%lu CONN=%ld BAUD=%lu RX=%lu TX=%lu BAD=%lu PARSE=%lu OF=%lu QFULL=%lu DMA=%lu DPOS=%u DEV=%lu LAST=%s\n",
                 (unsigned long)g_esp8266_tcp_control_ready,
                 (long)g_esp8266_tcp_control_active_link_id,
                 (unsigned long)g_esp8266_tcp_control_uart_baudrate,
                 (unsigned long)g_esp8266_tcp_control_rx_count,
                 (unsigned long)g_esp8266_tcp_control_tx_count,
                 (unsigned long)g_esp8266_tcp_control_bad_cmd_count,
                 (unsigned long)g_esp8266_tcp_control_parse_error_count,
                 (unsigned long)g_esp8266_tcp_control_rx_overflow_count,
                 (unsigned long)g_esp8266_tcp_control_tx_queue_full_count,
                 (unsigned long)g_esp8266_transport_dma_event_count,
                 (unsigned int)g_esp8266_transport_dma_last_position,
                 (unsigned long)g_esp8266_transport_dma_last_event,
                 (const char *)g_esp8266_tcp_control_last_cmd);
        return true;
    }

    if (strncmp(cmd, "OSC:RUN=", 8U) == 0)
    {
        if (!parse_bool_value(&cmd[8], &bool_value))
        {
            return false;
        }
        ui_backend_data_set_osc_running(bool_value != 0U);
        ack_demo_cmd(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_RUNNING,
                     UI_CH_NONE, 0U, (float)bool_value, (int32_t)bool_value, bool_value);
        snprintf(response, response_size, "OK OSC:RUN=%lu\n", (unsigned long)bool_value);
        return true;
    }

    if (strncmp(cmd, "OSC:CH1:SCALE=", 14U) == 0)
    {
        if (!parse_float_value(&cmd[14], &value))
        {
            return false;
        }
        ui_backend_data_set_osc_voltage_scale(UI_CH_1, value);
        ack_demo_cmd(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_VOLTAGE_SCALE,
                     UI_CH_1, 0U, value, 0, 0U);
        snprintf(response, response_size, "OK OSC:CH1:SCALE=%.6g\n", (double)value);
        return true;
    }

    if (strncmp(cmd, "OSC:TIME:SCALE=", 15U) == 0)
    {
        if (!parse_float_value(&cmd[15], &value))
        {
            return false;
        }
        ui_backend_data_set_osc_time_scale(value);
        ack_demo_cmd(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_TIME_SCALE,
                     UI_CH_NONE, 0U, value, 0, 0U);
        snprintf(response, response_size, "OK OSC:TIME:SCALE=%.6g\n", (double)value);
        return true;
    }

    if (strncmp(cmd, "AWG:CH1:FREQ=", 13U) == 0)
    {
        if (!parse_float_value(&cmd[13], &value))
        {
            return false;
        }
        ui_backend_data_set_awg_param(UI_CH_1, AWG_PARAM_FREQ, value);
        ack_demo_cmd(UI_BACKEND_DOMAIN_AWG, UI_BACKEND_CMD_AWG_SET_PARAM,
                     UI_CH_1, AWG_PARAM_FREQ, value, 0, 0U);
        snprintf(response, response_size, "OK AWG:CH1:FREQ=%.6g\n", (double)value);
        return true;
    }

    if (strncmp(cmd, "AWG:CH1:VPP=", 12U) == 0)
    {
        if (!parse_float_value(&cmd[12], &value))
        {
            return false;
        }
        ui_backend_data_set_awg_param(UI_CH_1, AWG_PARAM_VPP, value);
        ack_demo_cmd(UI_BACKEND_DOMAIN_AWG, UI_BACKEND_CMD_AWG_SET_PARAM,
                     UI_CH_1, AWG_PARAM_VPP, value, 0, 0U);
        snprintf(response, response_size, "OK AWG:CH1:VPP=%.6g\n", (double)value);
        return true;
    }

    if (strncmp(cmd, "LCR:EN=", 7U) == 0)
    {
        return handle_set_bool(&cmd[7], ui_backend_data_set_lcr_enabled,
                               UI_BACKEND_DOMAIN_LCR, UI_BACKEND_CMD_LCR_SET_ENABLED,
                               response, response_size);
    }

    return false;
}

static void remember_response(const char *response)
{
    memset((void *)g_esp8266_tcp_control_last_response, 0,
           sizeof(g_esp8266_tcp_control_last_response));
    strncpy((char *)g_esp8266_tcp_control_last_response, response,
            sizeof(g_esp8266_tcp_control_last_response) - 1U);
}

static bool tx_enqueue(uint32_t link_id, const char *response)
{
    uint32_t next = s_tx_head + 1U;
    if (next >= ESP8266_TCP_CONTROL_TX_QUEUE_DEPTH)
    {
        next = 0U;
    }

    if (next == s_tx_tail)
    {
        g_esp8266_tcp_control_tx_queue_full_count++;
        return false;
    }

    s_tx_queue[s_tx_head].used = 1U;
    s_tx_queue[s_tx_head].link_id = link_id;
    memset(s_tx_queue[s_tx_head].data, 0, sizeof(s_tx_queue[s_tx_head].data));
    strncpy(s_tx_queue[s_tx_head].data, response, sizeof(s_tx_queue[s_tx_head].data) - 1U);
    s_tx_head = next;
    return true;
}

static bool tx_dequeue(tcp_tx_item_t *item)
{
    if ((item == NULL) || (s_tx_tail == s_tx_head) || (s_tx_queue[s_tx_tail].used == 0U))
    {
        return false;
    }

    *item = s_tx_queue[s_tx_tail];
    memset(&s_tx_queue[s_tx_tail], 0, sizeof(s_tx_queue[s_tx_tail]));
    s_tx_tail++;
    if (s_tx_tail >= ESP8266_TCP_CONTROL_TX_QUEUE_DEPTH)
    {
        s_tx_tail = 0U;
    }
    return true;
}

static void handle_command_line(uint32_t link_id, char *line)
{
    char *cmd = trim_line(line);
    char response[ESP8266_TCP_CONTROL_TX_MAX];
    bool ok;
    uint32_t start_ms = HAL_GetTick();

    if (*cmd == '\0')
    {
        snprintf(response, sizeof(response), "ERR BAD_CMD\n");
        ok = false;
    }
    else
    {
        memset((void *)g_esp8266_tcp_control_last_cmd, 0,
               sizeof(g_esp8266_tcp_control_last_cmd));
        strncpy((char *)g_esp8266_tcp_control_last_cmd, cmd,
                sizeof(g_esp8266_tcp_control_last_cmd) - 1U);

        ok = process_command(cmd, response, sizeof(response));
        if (!ok)
        {
            snprintf(response, sizeof(response), "ERR BAD_CMD\n");
        }
    }

    if (!ok)
    {
        g_esp8266_tcp_control_bad_cmd_count++;
    }

    remember_response(response);
    g_esp8266_tcp_control_last_link_id = (int32_t)link_id;
    g_esp8266_tcp_control_rx_count++;
    (void)tx_enqueue(link_id, response);

    g_esp8266_tcp_control_latency_last_ms = HAL_GetTick() - start_ms;
    if (g_esp8266_tcp_control_latency_last_ms > g_esp8266_tcp_control_latency_max_ms)
    {
        g_esp8266_tcp_control_latency_max_ms = g_esp8266_tcp_control_latency_last_ms;
    }
}

static void handle_ipd_payload(uint32_t link_id, const char *payload, uint32_t len)
{
    if ((g_esp8266_tcp_control_active_link_id >= 0) &&
        ((uint32_t)g_esp8266_tcp_control_active_link_id != link_id))
    {
        if (link_id < 32U)
        {
            s_pending_close_mask |= (1UL << link_id);
        }
        return;
    }

    if (g_esp8266_tcp_control_active_link_id < 0)
    {
        g_esp8266_tcp_control_active_link_id = (int32_t)link_id;
        g_esp8266_tcp_control_connection_state = 1U;
    }

    for (uint32_t i = 0U; i < len; i++)
    {
        char ch = payload[i];
        if (ch == '\r')
        {
            continue;
        }
        if (ch == '\n')
        {
            s_rx_line[s_rx_line_len] = '\0';
            handle_command_line(link_id, s_rx_line);
            s_rx_line_len = 0U;
            s_rx_line[0] = '\0';
            continue;
        }
        if (s_rx_line_len >= (ESP8266_TCP_CONTROL_RX_LINE_MAX - 1U))
        {
            s_rx_line_len = 0U;
            s_rx_line[0] = '\0';
            g_esp8266_tcp_control_bad_cmd_count++;
            remember_response("ERR BAD_CMD\n");
            (void)tx_enqueue(link_id, "ERR BAD_CMD\n");
            continue;
        }
        s_rx_line[s_rx_line_len++] = ch;
    }
}

static void remember_at_error(const char *line)
{
    memset((void *)g_esp8266_tcp_control_last_at_error, 0,
           sizeof(g_esp8266_tcp_control_last_at_error));
    if (line != NULL)
    {
        strncpy((char *)g_esp8266_tcp_control_last_at_error, line,
                sizeof(g_esp8266_tcp_control_last_at_error) - 1U);
    }
}

static int parse_link_line(const char *line, const char *suffix)
{
    char *end;
    long link;
    size_t suffix_len;

    if ((line == NULL) || (suffix == NULL))
    {
        return -1;
    }

    link = strtol(line, &end, 10);
    suffix_len = strlen(suffix);
    if ((end == line) || (link < 0) || (link > 4))
    {
        return -1;
    }
    if ((strlen(end) >= suffix_len) && (strcmp(end, suffix) == 0))
    {
        return (int)link;
    }
    return -1;
}

static void handle_unsolicited_line(const char *line)
{
    int link;

    link = parse_link_line(line, ",CONNECT");
    if (link >= 0)
    {
        if (g_esp8266_tcp_control_active_link_id < 0)
        {
            g_esp8266_tcp_control_active_link_id = link;
            g_esp8266_tcp_control_connection_state = 1U;
            s_rx_line_len = 0U;
        }
        else if (g_esp8266_tcp_control_active_link_id != link)
        {
            s_pending_close_mask |= (1UL << (uint32_t)link);
        }
        return;
    }

    link = parse_link_line(line, ",CLOSED");
    if (link >= 0)
    {
        if (g_esp8266_tcp_control_active_link_id == link)
        {
            g_esp8266_tcp_control_active_link_id = -1;
            g_esp8266_tcp_control_connection_state = 0U;
            s_rx_line_len = 0U;
        }
        return;
    }

    if ((strcmp(line, "ERROR") == 0) || (strcmp(line, "FAIL") == 0) ||
        (strncmp(line, "busy", 4U) == 0))
    {
        remember_at_error(line);
    }
}

static void dispatch_event(const esp8266_at_event_t *event)
{
    if (event == NULL)
    {
        return;
    }

    switch (event->type)
    {
    case ESP8266_AT_EVENT_LINE:
        handle_unsolicited_line(event->line);
        break;

    case ESP8266_AT_EVENT_IPD:
        if (event->payload_truncated != 0U)
        {
            g_esp8266_tcp_control_parse_error_count++;
        }
        if (event->link_id >= 0)
        {
            handle_ipd_payload((uint32_t)event->link_id, event->payload, event->payload_len);
        }
        break;

    case ESP8266_AT_EVENT_PARSE_ERROR:
        g_esp8266_tcp_control_parse_error_count++;
        break;

    default:
        break;
    }
}

static int poll_event(esp8266_at_event_t *event, uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    uint8_t byte;

    do
    {
        while (esp8266_transport_read_byte(&byte))
        {
            if (esp8266_at_parser_feed(&s_parser, byte, event))
            {
                return 1;
            }
        }
        tx_thread_sleep(1);
    } while ((HAL_GetTick() - start) < timeout_ms);

    return 0;
}

static esp8266_status_t wait_for_at_result(const char *token, uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    esp8266_at_event_t event;

    while ((HAL_GetTick() - start) < timeout_ms)
    {
        if (!poll_event(&event, 20U))
        {
            continue;
        }

        if ((token != NULL) && (event.type == ESP8266_AT_EVENT_PROMPT) && (strcmp(token, ">") == 0))
        {
            return ESP8266_OK;
        }

        if (event.type == ESP8266_AT_EVENT_LINE)
        {
            if ((token != NULL) && (strcmp(event.line, token) == 0))
            {
                return ESP8266_OK;
            }
            if (((token == NULL) || (strcmp(token, "OK") == 0)) &&
                (strcmp(event.line, "OK") == 0))
            {
                return ESP8266_OK;
            }
            if ((strcmp(event.line, "ERROR") == 0) || (strcmp(event.line, "FAIL") == 0) ||
                (strncmp(event.line, "busy", 4U) == 0))
            {
                remember_at_error(event.line);
                return ESP8266_ERROR;
            }
        }

        dispatch_event(&event);
    }

    return ESP8266_TIMEOUT;
}

static esp8266_status_t send_cmd_wait_ok(const char *cmd, uint32_t timeout_ms)
{
    esp8266_status_t status = esp8266_transport_send_cmd(cmd, timeout_ms);
    if (status != ESP8266_OK)
    {
        return status;
    }

    return wait_for_at_result("OK", timeout_ms);
}

static esp8266_status_t set_local_uart_baudrate(UART_HandleTypeDef *huart, uint32_t baudrate)
{
    if ((huart == NULL) || (baudrate == 0U))
    {
        return ESP8266_INVALID_ARG;
    }

    if (HAL_UART_AbortReceive(huart) != HAL_OK)
    {
        return ESP8266_ERROR;
    }

    huart->Init.BaudRate = baudrate;
    if (HAL_UART_Init(huart) != HAL_OK)
    {
        return ESP8266_ERROR;
    }

    if (esp8266_transport_init(huart) != ESP8266_OK)
    {
        return ESP8266_ERROR;
    }
    if (esp8266_transport_start_rx() != ESP8266_OK)
    {
        return ESP8266_ERROR;
    }

    esp8266_at_parser_init(&s_parser);
    esp8266_transport_discard_rx();
    g_esp8266_tcp_control_uart_baudrate = baudrate;
    return ESP8266_OK;
}

static esp8266_status_t switch_runtime_baudrate(UART_HandleTypeDef *huart, uint32_t baudrate)
{
    char cmd[64];
    int cmd_len;
    esp8266_status_t status;

    if (huart->Init.BaudRate == baudrate)
    {
        g_esp8266_tcp_control_uart_baudrate = baudrate;
        return ESP8266_OK;
    }

    cmd_len = snprintf(cmd, sizeof(cmd), "AT+UART_CUR=%lu,8,1,0,0",
                       (unsigned long)baudrate);
    if ((cmd_len <= 0) || ((size_t)cmd_len >= sizeof(cmd)))
    {
        return ESP8266_ERROR;
    }

    status = send_cmd_wait_ok(cmd, 1000U);
    if (status != ESP8266_OK)
    {
        return status;
    }

    status = set_local_uart_baudrate(huart, baudrate);
    if (status != ESP8266_OK)
    {
        return status;
    }

    tx_thread_sleep(2U);
    return send_cmd_wait_ok("AT", 1000U);
}

static esp8266_status_t restore_startup_baudrate(UART_HandleTypeDef *huart,
                                                  uint32_t startup_baudrate)
{
    esp8266_status_t status;

    status = esp8266_hard_reset(500U);
    if (status != ESP8266_OK)
    {
        return status;
    }
    status = set_local_uart_baudrate(huart, startup_baudrate);
    if (status != ESP8266_OK)
    {
        return status;
    }
    tx_thread_sleep(2U);
    return send_cmd_wait_ok("AT", 1000U);
}

static esp8266_status_t tcp_send(uint32_t link_id, const char *response)
{
    char cmd[ESP8266_TCP_CONTROL_CMD_MAX];
    uint32_t response_len;
    int cmd_len;
    esp8266_status_t status;

    if (response == NULL)
    {
        return ESP8266_INVALID_ARG;
    }

    response_len = (uint32_t)strlen(response);
    if (response_len == 0U)
    {
        return ESP8266_INVALID_ARG;
    }

    cmd_len = snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%lu,%lu",
                       (unsigned long)link_id,
                       (unsigned long)response_len);
    if ((cmd_len <= 0) || ((size_t)cmd_len >= sizeof(cmd)))
    {
        return ESP8266_ERROR;
    }

    status = esp8266_transport_send_cmd(cmd, 1000U);
    if (status != ESP8266_OK)
    {
        return status;
    }

    status = wait_for_at_result(">", 1200U);
    if (status != ESP8266_OK)
    {
        return status;
    }

    status = esp8266_transport_send_raw((const uint8_t *)response, response_len, 1000U);
    if (status != ESP8266_OK)
    {
        return status;
    }

    return wait_for_at_result("SEND OK", 2000U);
}

static void drain_tx_queue(void)
{
    tcp_tx_item_t item;

    while (tx_dequeue(&item))
    {
        g_esp8266_tcp_control_last_send_status = tcp_send(item.link_id, item.data);
        if (g_esp8266_tcp_control_last_send_status == ESP8266_OK)
        {
            g_esp8266_tcp_control_tx_count++;
        }
        else
        {
            remember_at_error("CIPSEND failed");
            break;
        }
    }
}

static void close_link(uint32_t link_id)
{
    char cmd[ESP8266_TCP_CONTROL_CMD_MAX];

    snprintf(cmd, sizeof(cmd), "AT+CIPCLOSE=%lu", (unsigned long)link_id);
    (void)send_cmd_wait_ok(cmd, 1000U);
}

static void drain_pending_closes(void)
{
    for (uint32_t link_id = 0U; link_id < 5U; link_id++)
    {
        uint32_t mask = (1UL << link_id);
        if ((s_pending_close_mask & mask) != 0U)
        {
            s_pending_close_mask &= ~mask;
            close_link(link_id);
        }
    }
}

static esp8266_status_t collect_cifsr(void)
{
    uint32_t start;
    size_t used = 0U;
    esp8266_at_event_t event;
    esp8266_status_t status = esp8266_transport_send_cmd("AT+CIFSR", 1000U);

    if (status != ESP8266_OK)
    {
        return status;
    }

    start = HAL_GetTick();
    while ((HAL_GetTick() - start) < 1500U)
    {
        if (!poll_event(&event, 20U))
        {
            continue;
        }

        if (event.type == ESP8266_AT_EVENT_LINE)
        {
            if (strcmp(event.line, "OK") == 0)
            {
                return (used > 0U) ? ESP8266_OK : ESP8266_ERROR;
            }
            if ((strcmp(event.line, "ERROR") == 0) || (strcmp(event.line, "FAIL") == 0))
            {
                remember_at_error(event.line);
                return ESP8266_ERROR;
            }

            int n = snprintf((char *)&g_esp8266_tcp_control_ip_info[used],
                             sizeof(g_esp8266_tcp_control_ip_info) - used,
                             "%s\n",
                             event.line);
            if (n > 0)
            {
                used += (size_t)n;
                if (used >= sizeof(g_esp8266_tcp_control_ip_info))
                {
                    used = sizeof(g_esp8266_tcp_control_ip_info) - 1U;
                }
            }
        }
        else
        {
            dispatch_event(&event);
        }
    }

    return ESP8266_TIMEOUT;
}

static esp8266_status_t setup_softap_server(void)
{
    char cmd[ESP8266_TCP_CONTROL_CMD_MAX];

    g_esp8266_tcp_control_cwmode_status = send_cmd_wait_ok("AT+CWMODE=2", 2000U);
    if (g_esp8266_tcp_control_cwmode_status != ESP8266_OK)
    {
        return g_esp8266_tcp_control_cwmode_status;
    }

    snprintf(cmd, sizeof(cmd), "AT+CWSAP=\"%s\",\"%s\",%u,%u",
             ESP8266_TCP_CONTROL_DEMO_AP_SSID,
             ESP8266_TCP_CONTROL_DEMO_AP_PASSWORD,
             (unsigned int)ESP8266_TCP_CONTROL_DEMO_AP_CHANNEL,
             (unsigned int)ESP8266_TCP_CONTROL_DEMO_AP_ENCRYPTION);
    g_esp8266_tcp_control_cwsap_status = send_cmd_wait_ok(cmd, 3000U);
    if (g_esp8266_tcp_control_cwsap_status != ESP8266_OK)
    {
        return g_esp8266_tcp_control_cwsap_status;
    }

    g_esp8266_tcp_control_cipmux_status = send_cmd_wait_ok("AT+CIPMUX=1", 1000U);
    if (g_esp8266_tcp_control_cipmux_status != ESP8266_OK)
    {
        return g_esp8266_tcp_control_cipmux_status;
    }

    snprintf(cmd, sizeof(cmd), "AT+CIPSERVER=1,%u",
             (unsigned int)ESP8266_TCP_CONTROL_DEMO_PORT);
    g_esp8266_tcp_control_cipserver_status = send_cmd_wait_ok(cmd, 1000U);
    if (g_esp8266_tcp_control_cipserver_status != ESP8266_OK)
    {
        return g_esp8266_tcp_control_cipserver_status;
    }

    g_esp8266_tcp_control_cifsr_status = collect_cifsr();
    return g_esp8266_tcp_control_cifsr_status;
}

static esp8266_status_t setup_sta_server(void)
{
    char cmd[ESP8266_TCP_CONTROL_CMD_MAX];
    int cmd_len;

    if ((ESP8266_TCP_TEST_STA_SSID[0] == '\0') ||
        (ESP8266_TCP_TEST_STA_PASSWORD[0] == '\0'))
    {
        g_esp8266_tcp_control_cwjap_status = ESP8266_INVALID_ARG;
        return ESP8266_INVALID_ARG;
    }

    g_esp8266_tcp_control_cwmode_status = send_cmd_wait_ok("AT+CWMODE=1", 2000U);
    if (g_esp8266_tcp_control_cwmode_status != ESP8266_OK)
    {
        return g_esp8266_tcp_control_cwmode_status;
    }

    (void)send_cmd_wait_ok("AT+CWQAP", 2000U);

    cmd_len = snprintf(cmd, sizeof(cmd), "AT+CWJAP=\"%s\",\"%s\"",
                       ESP8266_TCP_TEST_STA_SSID,
                       ESP8266_TCP_TEST_STA_PASSWORD);
    if ((cmd_len <= 0) || ((size_t)cmd_len >= sizeof(cmd)))
    {
        g_esp8266_tcp_control_cwjap_status = ESP8266_ERROR;
        return ESP8266_ERROR;
    }

    g_esp8266_tcp_control_cwjap_status = send_cmd_wait_ok(cmd, 20000U);
    if (g_esp8266_tcp_control_cwjap_status != ESP8266_OK)
    {
        return g_esp8266_tcp_control_cwjap_status;
    }

    g_esp8266_tcp_control_cipmux_status = send_cmd_wait_ok("AT+CIPMUX=1", 1000U);
    if (g_esp8266_tcp_control_cipmux_status != ESP8266_OK)
    {
        return g_esp8266_tcp_control_cipmux_status;
    }

    snprintf(cmd, sizeof(cmd), "AT+CIPSERVER=1,%u",
             (unsigned int)ESP8266_TCP_CONTROL_DEMO_PORT);
    g_esp8266_tcp_control_cipserver_status = send_cmd_wait_ok(cmd, 1000U);
    if (g_esp8266_tcp_control_cipserver_status != ESP8266_OK)
    {
        return g_esp8266_tcp_control_cipserver_status;
    }

    g_esp8266_tcp_control_cifsr_status = collect_cifsr();
    return g_esp8266_tcp_control_cifsr_status;
}

void esp8266_tcp_control_demo_run(UART_HandleTypeDef *huart)
{
    esp8266_at_event_t event;
    uint32_t startup_baudrate;

    reset_debug_state();
    startup_baudrate = huart->Init.BaudRate;
    g_esp8266_tcp_control_uart_baudrate = startup_baudrate;

    g_esp8266_tcp_control_init_status = esp8266_init(huart);
    if (g_esp8266_tcp_control_init_status != ESP8266_OK)
    {
        return;
    }

    if (esp8266_transport_init(huart) != ESP8266_OK)
    {
        g_esp8266_tcp_control_init_status = ESP8266_ERROR;
        return;
    }

    if (esp8266_transport_start_rx() != ESP8266_OK)
    {
        g_esp8266_tcp_control_init_status = ESP8266_ERROR;
        return;
    }

    esp8266_transport_discard_rx();

    g_esp8266_tcp_control_at_status = send_cmd_wait_ok("AT", 1000U);
    if ((g_esp8266_tcp_control_at_status != ESP8266_OK) &&
        (ESP8266_UART_BAUDRATE != startup_baudrate))
    {
        remember_at_error("AT startup baud retry");
        if (set_local_uart_baudrate(huart, ESP8266_UART_BAUDRATE) == ESP8266_OK)
        {
            tx_thread_sleep(2U);
            g_esp8266_tcp_control_at_status = send_cmd_wait_ok("AT", 1000U);
        }
    }
    if (g_esp8266_tcp_control_at_status != ESP8266_OK)
    {
        return;
    }

    if (send_cmd_wait_ok("ATE0", 1000U) != ESP8266_OK)
    {
        return;
    }

    g_esp8266_tcp_control_baud_switch_status =
        switch_runtime_baudrate(huart, ESP8266_UART_BAUDRATE);
    if (g_esp8266_tcp_control_baud_switch_status != ESP8266_OK)
    {
        remember_at_error("UART baud switch failed");
        if (restore_startup_baudrate(huart, startup_baudrate) != ESP8266_OK)
        {
            return;
        }
        (void)send_cmd_wait_ok("ATE0", 1000U);
    }

    if (ESP8266_TCP_TEST_MODE == ESP8266_TCP_CONTROL_DEMO_MODE_STA)
    {
        if (setup_sta_server() != ESP8266_OK)
        {
            return;
        }
    }
    else if (ESP8266_TCP_TEST_MODE == ESP8266_TCP_CONTROL_DEMO_MODE_AP)
    {
        if (setup_softap_server() != ESP8266_OK)
        {
            return;
        }
    }
    else
    {
        g_esp8266_tcp_control_cwmode_status = ESP8266_INVALID_ARG;
        return;
    }

    g_esp8266_tcp_control_ready = 1U;
    g_esp8266_tcp_control_loop_running = 1U;

    while (1)
    {
        while (poll_event(&event, 5U))
        {
            dispatch_event(&event);
            drain_tx_queue();
            drain_pending_closes();
            g_esp8266_tcp_control_rx_overflow_count = g_esp8266_transport_rx_overflow_count;
            g_esp8266_tcp_control_uart_error_count = g_esp8266_transport_uart_error_count;
        }

        drain_tx_queue();
        drain_pending_closes();
        g_esp8266_tcp_control_rx_overflow_count = g_esp8266_transport_rx_overflow_count;
        g_esp8266_tcp_control_uart_error_count = g_esp8266_transport_uart_error_count;
        tx_thread_sleep(1);
    }
}
