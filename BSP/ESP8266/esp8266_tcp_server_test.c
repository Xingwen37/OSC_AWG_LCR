#include "esp8266_tcp_server_test.h"

#include <stdio.h>
#include <string.h>

#define ESP8266_TCP_TEST_CMD_MAX 160U

volatile uint32_t g_esp8266_tcp_test_done;
volatile uint32_t g_esp8266_tcp_server_ready;
volatile uint32_t g_esp8266_tcp_loop_running;
volatile uint32_t g_esp8266_tcp_echo_count;
volatile uint32_t g_esp8266_tcp_parse_error_count;
volatile uint32_t g_esp8266_tcp_mode;

volatile esp8266_status_t g_esp8266_tcp_init_status;
volatile esp8266_status_t g_esp8266_tcp_at_status;
volatile esp8266_status_t g_esp8266_tcp_ate0_status;
volatile esp8266_status_t g_esp8266_tcp_cwmode_status;
volatile esp8266_status_t g_esp8266_tcp_cwsap_status;
volatile esp8266_status_t g_esp8266_tcp_cwjap_status;
volatile esp8266_status_t g_esp8266_tcp_cipmux_status;
volatile esp8266_status_t g_esp8266_tcp_cipserver_status;
volatile esp8266_status_t g_esp8266_tcp_cifsr_status;
volatile esp8266_status_t g_esp8266_tcp_last_send_status;

volatile int32_t g_esp8266_tcp_last_link_id;
volatile uint32_t g_esp8266_tcp_last_rx_len;
volatile char g_esp8266_tcp_last_rx[ESP8266_TCP_TEST_PAYLOAD_MAX + 1U];
volatile char g_esp8266_tcp_ip_info[160];

static esp8266_status_t esp8266_tcp_send_cmd_wait_ok(const char *cmd, uint32_t timeout_ms)
{
    esp8266_status_t status = esp8266_send_cmd(cmd, timeout_ms);
    if (status != ESP8266_OK)
    {
        return status;
    }

    return esp8266_wait_for("OK", timeout_ms);
}

static void esp8266_tcp_reset_debug_state(void)
{
    g_esp8266_tcp_test_done = 0U;
    g_esp8266_tcp_server_ready = 0U;
    g_esp8266_tcp_loop_running = 0U;
    g_esp8266_tcp_echo_count = 0U;
    g_esp8266_tcp_parse_error_count = 0U;
    g_esp8266_tcp_mode = ESP8266_TCP_TEST_MODE;
    g_esp8266_tcp_last_link_id = -1;
    g_esp8266_tcp_last_rx_len = 0U;
    g_esp8266_tcp_last_send_status = ESP8266_TIMEOUT;
    memset((void *)g_esp8266_tcp_last_rx, 0, sizeof(g_esp8266_tcp_last_rx));
    memset((void *)g_esp8266_tcp_ip_info, 0, sizeof(g_esp8266_tcp_ip_info));
}

static esp8266_status_t esp8266_tcp_setup_ap(char *cmd, size_t cmd_size)
{
    g_esp8266_tcp_cwmode_status = esp8266_tcp_send_cmd_wait_ok("AT+CWMODE=2", 2000U);
    if (g_esp8266_tcp_cwmode_status != ESP8266_OK)
    {
        return g_esp8266_tcp_cwmode_status;
    }

    snprintf(cmd, cmd_size, "AT+CWSAP=\"%s\",\"%s\",%u,%u",
             ESP8266_TCP_TEST_AP_SSID,
             ESP8266_TCP_TEST_AP_PASSWORD,
             (unsigned int)ESP8266_TCP_TEST_AP_CHANNEL,
             (unsigned int)ESP8266_TCP_TEST_AP_ENCRYPTION);
    g_esp8266_tcp_cwsap_status = esp8266_tcp_send_cmd_wait_ok(cmd, 3000U);
    return g_esp8266_tcp_cwsap_status;
}

static esp8266_status_t esp8266_tcp_setup_sta(char *cmd, size_t cmd_size)
{
    int cmd_len;

    if ((ESP8266_TCP_TEST_STA_SSID[0] == '\0') || (ESP8266_TCP_TEST_STA_PASSWORD[0] == '\0'))
    {
        g_esp8266_tcp_cwjap_status = ESP8266_INVALID_ARG;
        return ESP8266_INVALID_ARG;
    }

    g_esp8266_tcp_cwmode_status = esp8266_tcp_send_cmd_wait_ok("AT+CWMODE=1", 2000U);
    if (g_esp8266_tcp_cwmode_status != ESP8266_OK)
    {
        return g_esp8266_tcp_cwmode_status;
    }

    (void)esp8266_tcp_send_cmd_wait_ok("AT+CWQAP", 2000U);

    cmd_len = snprintf(cmd, cmd_size, "AT+CWJAP=\"%s\",\"%s\"",
                       ESP8266_TCP_TEST_STA_SSID,
                       ESP8266_TCP_TEST_STA_PASSWORD);
    if ((cmd_len <= 0) || ((size_t)cmd_len >= cmd_size))
    {
        g_esp8266_tcp_cwjap_status = ESP8266_ERROR;
        return ESP8266_ERROR;
    }

    g_esp8266_tcp_cwjap_status = esp8266_tcp_send_cmd_wait_ok(cmd, 20000U);
    return g_esp8266_tcp_cwjap_status;
}

static esp8266_status_t esp8266_tcp_collect_cifsr(void)
{
    size_t read_len = 0U;
    esp8266_status_t status;

    status = esp8266_send_cmd("AT+CIFSR", 1000U);
    if (status != ESP8266_OK)
    {
        return status;
    }

    status = esp8266_read((uint8_t *)g_esp8266_tcp_ip_info,
                          sizeof(g_esp8266_tcp_ip_info) - 1U,
                          &read_len,
                          1200U);
    ((char *)g_esp8266_tcp_ip_info)[sizeof(g_esp8266_tcp_ip_info) - 1U] = '\0';

    if (read_len > 0U)
    {
        return ESP8266_OK;
    }

    return status;
}

static int esp8266_tcp_read_digit(uint32_t timeout_ms, uint8_t *digit)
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

static int esp8266_tcp_read_uint_until(char delimiter, uint32_t timeout_ms, uint32_t *value)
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

static int esp8266_tcp_wait_for_ipd(uint32_t timeout_ms)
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

static int esp8266_tcp_read_ipd_frame(uint32_t *link_id, uint8_t *payload, uint32_t *payload_len)
{
    uint8_t digit = 0U;
    uint32_t len = 0U;
    uint32_t copy_len;

    int rc = esp8266_tcp_read_digit(1000U, &digit);
    if (rc != 1)
    {
        return rc;
    }

    uint8_t comma = 0U;
    if (esp8266_read(&comma, 1U, NULL, 1000U) != ESP8266_OK)
    {
        return 0;
    }
    if (comma != (uint8_t)',')
    {
        return -1;
    }

    rc = esp8266_tcp_read_uint_until(':', 1000U, &len);
    if (rc != 1)
    {
        return rc;
    }

    copy_len = len;
    if (copy_len > ESP8266_TCP_TEST_PAYLOAD_MAX)
    {
        copy_len = ESP8266_TCP_TEST_PAYLOAD_MAX;
    }

    size_t got = 0U;
    if (esp8266_read(payload, copy_len, &got, 1000U) != ESP8266_OK || got != copy_len)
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

    *link_id = (uint32_t)digit;
    *payload_len = copy_len;
    return 1;
}

static esp8266_status_t esp8266_tcp_echo(uint32_t link_id, const uint8_t *payload, uint32_t payload_len)
{
    char cmd[ESP8266_TCP_TEST_CMD_MAX];
    int cmd_len;
    esp8266_status_t status;

    if ((payload == NULL) || (payload_len == 0U))
    {
        return ESP8266_INVALID_ARG;
    }

    cmd_len = snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%lu,%lu",
                       (unsigned long)link_id,
                       (unsigned long)payload_len);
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

    status = esp8266_send_raw(payload, payload_len, 1000U);
    if (status != ESP8266_OK)
    {
        return status;
    }

    return esp8266_wait_for("SEND OK", 2000U);
}

static void esp8266_tcp_echo_loop(void)
{
    uint8_t payload[ESP8266_TCP_TEST_PAYLOAD_MAX];
    uint32_t link_id = 0U;
    uint32_t payload_len = 0U;

    g_esp8266_tcp_loop_running = 1U;

    while (1)
    {
        if (esp8266_tcp_wait_for_ipd(250U) == 0)
        {
            continue;
        }

        int rc = esp8266_tcp_read_ipd_frame(&link_id, payload, &payload_len);
        if (rc != 1)
        {
            g_esp8266_tcp_parse_error_count++;
            continue;
        }

        memset((void *)g_esp8266_tcp_last_rx, 0, sizeof(g_esp8266_tcp_last_rx));
        memcpy((void *)g_esp8266_tcp_last_rx, payload, payload_len);
        g_esp8266_tcp_last_link_id = (int32_t)link_id;
        g_esp8266_tcp_last_rx_len = payload_len;

        g_esp8266_tcp_last_send_status = esp8266_tcp_echo(link_id, payload, payload_len);
        if (g_esp8266_tcp_last_send_status == ESP8266_OK)
        {
            g_esp8266_tcp_echo_count++;
        }
    }
}

void esp8266_tcp_server_startup_test(UART_HandleTypeDef *huart)
{
    char cmd[ESP8266_TCP_TEST_CMD_MAX];

    esp8266_tcp_reset_debug_state();

    g_esp8266_tcp_init_status = esp8266_init(huart);
    if (g_esp8266_tcp_init_status != ESP8266_OK)
    {
        g_esp8266_tcp_test_done = 1U;
        return;
    }

    g_esp8266_tcp_at_status = esp8266_at_test(1000U);
    if (g_esp8266_tcp_at_status != ESP8266_OK)
    {
        g_esp8266_tcp_test_done = 1U;
        return;
    }

    g_esp8266_tcp_ate0_status = esp8266_tcp_send_cmd_wait_ok("ATE0", 1000U);
    if (g_esp8266_tcp_ate0_status != ESP8266_OK)
    {
        g_esp8266_tcp_test_done = 1U;
        return;
    }

    if (ESP8266_TCP_TEST_MODE == ESP8266_TCP_TEST_MODE_STA)
    {
        if (esp8266_tcp_setup_sta(cmd, sizeof(cmd)) != ESP8266_OK)
        {
            g_esp8266_tcp_test_done = 1U;
            return;
        }
    }
    else if (ESP8266_TCP_TEST_MODE == ESP8266_TCP_TEST_MODE_AP)
    {
        if (esp8266_tcp_setup_ap(cmd, sizeof(cmd)) != ESP8266_OK)
        {
            g_esp8266_tcp_test_done = 1U;
            return;
        }
    }
    else
    {
        g_esp8266_tcp_cwmode_status = ESP8266_INVALID_ARG;
        g_esp8266_tcp_test_done = 1U;
        return;
    }

    g_esp8266_tcp_cipmux_status = esp8266_tcp_send_cmd_wait_ok("AT+CIPMUX=1", 1000U);
    if (g_esp8266_tcp_cipmux_status != ESP8266_OK)
    {
        g_esp8266_tcp_test_done = 1U;
        return;
    }

    snprintf(cmd, sizeof(cmd), "AT+CIPSERVER=1,%u", (unsigned int)ESP8266_TCP_TEST_PORT);
    g_esp8266_tcp_cipserver_status = esp8266_tcp_send_cmd_wait_ok(cmd, 1000U);
    if (g_esp8266_tcp_cipserver_status != ESP8266_OK)
    {
        g_esp8266_tcp_test_done = 1U;
        return;
    }

    g_esp8266_tcp_cifsr_status = esp8266_tcp_collect_cifsr();
    if (g_esp8266_tcp_cifsr_status != ESP8266_OK)
    {
        g_esp8266_tcp_test_done = 1U;
        return;
    }

    g_esp8266_tcp_server_ready = 1U;
    g_esp8266_tcp_test_done = 1U;

    esp8266_tcp_echo_loop();
}
