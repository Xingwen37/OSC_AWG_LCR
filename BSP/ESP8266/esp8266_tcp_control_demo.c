#include "esp8266_tcp_control_demo.h"

#include "bridge/ui_backend_cmd.h"
#include "bridge/ui_backend_data.h"
#include "common/ui_awg_meta.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ESP8266_TCP_CONTROL_CMD_MAX 160U

volatile uint32_t g_esp8266_tcp_control_ready;
volatile uint32_t g_esp8266_tcp_control_loop_running;
volatile uint32_t g_esp8266_tcp_control_rx_count;
volatile uint32_t g_esp8266_tcp_control_tx_count;
volatile uint32_t g_esp8266_tcp_control_bad_cmd_count;
volatile uint32_t g_esp8266_tcp_control_parse_error_count;
volatile uint32_t g_esp8266_tcp_control_mode;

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
volatile char g_esp8266_tcp_control_last_cmd[ESP8266_TCP_CONTROL_DEMO_PAYLOAD_MAX + 1U];
volatile char g_esp8266_tcp_control_last_response[ESP8266_TCP_CONTROL_DEMO_PAYLOAD_MAX + 1U];
volatile char g_esp8266_tcp_control_ip_info[160];

static esp8266_status_t send_cmd_wait_ok(const char *cmd, uint32_t timeout_ms)
{
    esp8266_status_t status = esp8266_send_cmd(cmd, timeout_ms);
    if (status != ESP8266_OK)
    {
        return status;
    }

    return esp8266_wait_for("OK", timeout_ms);
}

static void reset_debug_state(void)
{
    g_esp8266_tcp_control_ready = 0U;
    g_esp8266_tcp_control_loop_running = 0U;
    g_esp8266_tcp_control_rx_count = 0U;
    g_esp8266_tcp_control_tx_count = 0U;
    g_esp8266_tcp_control_bad_cmd_count = 0U;
    g_esp8266_tcp_control_parse_error_count = 0U;
    g_esp8266_tcp_control_mode = ESP8266_TCP_TEST_MODE;
    g_esp8266_tcp_control_last_send_status = ESP8266_TIMEOUT;
    g_esp8266_tcp_control_last_link_id = -1;
    memset((void *)g_esp8266_tcp_control_last_cmd, 0, sizeof(g_esp8266_tcp_control_last_cmd));
    memset((void *)g_esp8266_tcp_control_last_response, 0, sizeof(g_esp8266_tcp_control_last_response));
    memset((void *)g_esp8266_tcp_control_ip_info, 0, sizeof(g_esp8266_tcp_control_ip_info));
}

static esp8266_status_t collect_cifsr(void)
{
    size_t read_len = 0U;
    esp8266_status_t status = esp8266_send_cmd("AT+CIFSR", 1000U);
    if (status != ESP8266_OK)
    {
        return status;
    }

    status = esp8266_read((uint8_t *)g_esp8266_tcp_control_ip_info,
                          sizeof(g_esp8266_tcp_control_ip_info) - 1U,
                          &read_len,
                          1200U);
    ((char *)g_esp8266_tcp_control_ip_info)[sizeof(g_esp8266_tcp_control_ip_info) - 1U] = '\0';

    return (read_len > 0U) ? ESP8266_OK : status;
}

static int read_digit(uint32_t timeout_ms, uint8_t *digit)
{
    uint8_t ch;

    if (esp8266_read(&ch, 1U, NULL, timeout_ms) != ESP8266_OK)
    {
        return 0;
    }
    if ((ch < (uint8_t)'0') || (ch > (uint8_t)'9'))
    {
        return -1;
    }

    *digit = (uint8_t)(ch - (uint8_t)'0');
    return 1;
}

static int read_uint_until(char delimiter, uint32_t timeout_ms, uint32_t *value)
{
    uint8_t ch;
    uint32_t result = 0U;
    uint32_t digits = 0U;

    while (1)
    {
        if (esp8266_read(&ch, 1U, NULL, timeout_ms) != ESP8266_OK)
        {
            return 0;
        }

        if ((char)ch == delimiter)
        {
            if (digits == 0U)
            {
                return -1;
            }
            *value = result;
            return 1;
        }

        if ((ch < (uint8_t)'0') || (ch > (uint8_t)'9'))
        {
            return -1;
        }

        result = (result * 10U) + (uint32_t)(ch - (uint8_t)'0');
        digits++;
    }
}

static int wait_for_ipd(uint32_t timeout_ms)
{
    static const char token[] = "+IPD,";
    uint32_t matched = 0U;
    uint8_t ch;
    uint32_t start = HAL_GetTick();

    while ((HAL_GetTick() - start) < timeout_ms)
    {
        if (esp8266_read(&ch, 1U, NULL, 10U) != ESP8266_OK)
        {
            continue;
        }

        if ((char)ch == token[matched])
        {
            matched++;
            if (matched == (sizeof(token) - 1U))
            {
                return 1;
            }
        }
        else
        {
            matched = ((char)ch == token[0]) ? 1U : 0U;
        }
    }

    return 0;
}

static int read_ipd_frame(uint32_t *link_id, char *payload, uint32_t *payload_len)
{
    uint8_t digit = 0U;
    uint8_t comma = 0U;
    uint32_t len = 0U;
    uint32_t copy_len;
    size_t got = 0U;
    int rc;

    rc = read_digit(1000U, &digit);
    if (rc != 1)
    {
        return rc;
    }

    if (esp8266_read(&comma, 1U, NULL, 1000U) != ESP8266_OK)
    {
        return 0;
    }
    if (comma != (uint8_t)',')
    {
        return -1;
    }

    rc = read_uint_until(':', 1000U, &len);
    if (rc != 1)
    {
        return rc;
    }

    copy_len = len;
    if (copy_len > ESP8266_TCP_CONTROL_DEMO_PAYLOAD_MAX)
    {
        copy_len = ESP8266_TCP_CONTROL_DEMO_PAYLOAD_MAX;
    }

    if (esp8266_read((uint8_t *)payload, copy_len, &got, 1000U) != ESP8266_OK || got != copy_len)
    {
        return 0;
    }

    for (uint32_t i = copy_len; i < len; i++)
    {
        uint8_t drop;
        if (esp8266_read(&drop, 1U, NULL, 1000U) != ESP8266_OK)
        {
            return 0;
        }
    }

    payload[copy_len] = '\0';
    *link_id = (uint32_t)digit;
    *payload_len = copy_len;
    return 1;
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

    status = esp8266_send_cmd(cmd, 1000U);
    if (status != ESP8266_OK)
    {
        return status;
    }

    status = esp8266_wait_for(">", 1000U);
    if (status != ESP8266_OK)
    {
        return status;
    }

    status = esp8266_send_raw((const uint8_t *)response, response_len, 1000U);
    if (status != ESP8266_OK)
    {
        return status;
    }

    /* Drain the normal send completion when it is already available. Keep the
     * demo tolerant: ESP8266 may interleave CONNECT/CLOSED/IPD notifications,
     * and the response has already been handed to the module after '>'. */
    (void)esp8266_wait_for("SEND OK", 1500U);

    snprintf(cmd, sizeof(cmd), "AT+CIPCLOSE=%lu", (unsigned long)link_id);
    (void)send_cmd_wait_ok(cmd, 1000U);
    return ESP8266_OK;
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
                 "OK READY=%lu RX=%lu TX=%lu BAD=%lu LAST=%s\n",
                 (unsigned long)g_esp8266_tcp_control_ready,
                 (unsigned long)g_esp8266_tcp_control_rx_count,
                 (unsigned long)g_esp8266_tcp_control_tx_count,
                 (unsigned long)g_esp8266_tcp_control_bad_cmd_count,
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

static void handle_frame(uint32_t link_id, char *payload)
{
    char *cmd = trim_line(payload);
    char response[ESP8266_TCP_CONTROL_DEMO_PAYLOAD_MAX + 1U];
    bool ok;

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

    memset((void *)g_esp8266_tcp_control_last_response, 0,
           sizeof(g_esp8266_tcp_control_last_response));
    strncpy((char *)g_esp8266_tcp_control_last_response, response,
            sizeof(g_esp8266_tcp_control_last_response) - 1U);

    g_esp8266_tcp_control_last_link_id = (int32_t)link_id;
    g_esp8266_tcp_control_rx_count++;
    g_esp8266_tcp_control_last_send_status = tcp_send(link_id, response);
    if (g_esp8266_tcp_control_last_send_status == ESP8266_OK)
    {
        g_esp8266_tcp_control_tx_count++;
    }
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
    char payload[ESP8266_TCP_CONTROL_DEMO_PAYLOAD_MAX + 1U];
    uint32_t link_id = 0U;
    uint32_t payload_len = 0U;

    reset_debug_state();

    g_esp8266_tcp_control_init_status = esp8266_init(huart);
    if (g_esp8266_tcp_control_init_status != ESP8266_OK)
    {
        return;
    }

    g_esp8266_tcp_control_at_status = esp8266_at_test(1000U);
    if (g_esp8266_tcp_control_at_status != ESP8266_OK)
    {
        return;
    }

    if (send_cmd_wait_ok("ATE0", 1000U) != ESP8266_OK)
    {
        return;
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
        if (wait_for_ipd(250U) == 0)
        {
            continue;
        }

        int rc = read_ipd_frame(&link_id, payload, &payload_len);
        (void)payload_len;
        if (rc != 1)
        {
            g_esp8266_tcp_control_parse_error_count++;
            continue;
        }

        handle_frame(link_id, payload);
    }
}
