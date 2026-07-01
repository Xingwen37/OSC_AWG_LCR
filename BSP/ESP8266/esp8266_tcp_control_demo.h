#ifndef __ESP8266_TCP_CONTROL_DEMO_H
#define __ESP8266_TCP_CONTROL_DEMO_H

#include "esp8266.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ESP8266_TCP_CONTROL_DEMO_AP_SSID       "OSC_AWG_LCR"
#define ESP8266_TCP_CONTROL_DEMO_AP_PASSWORD   "12345678"
#define ESP8266_TCP_CONTROL_DEMO_AP_CHANNEL    5U
#define ESP8266_TCP_CONTROL_DEMO_AP_ENCRYPTION 3U
#define ESP8266_TCP_CONTROL_DEMO_PORT          5000U
#define ESP8266_TCP_CONTROL_DEMO_PAYLOAD_MAX   128U

#define ESP8266_TCP_CONTROL_DEMO_MODE_AP  1
#define ESP8266_TCP_CONTROL_DEMO_MODE_STA 2

#ifndef ESP8266_TCP_TEST_MODE
#define ESP8266_TCP_TEST_MODE ESP8266_TCP_CONTROL_DEMO_MODE_AP
#endif

#ifndef ESP8266_TCP_TEST_STA_SSID
#define ESP8266_TCP_TEST_STA_SSID ""
#endif

#ifndef ESP8266_TCP_TEST_STA_PASSWORD
#define ESP8266_TCP_TEST_STA_PASSWORD ""
#endif

extern volatile uint32_t g_esp8266_tcp_control_ready;
extern volatile uint32_t g_esp8266_tcp_control_loop_running;
extern volatile uint32_t g_esp8266_tcp_control_rx_count;
extern volatile uint32_t g_esp8266_tcp_control_tx_count;
extern volatile uint32_t g_esp8266_tcp_control_bad_cmd_count;
extern volatile uint32_t g_esp8266_tcp_control_parse_error_count;
extern volatile uint32_t g_esp8266_tcp_control_mode;
extern volatile uint32_t g_esp8266_tcp_control_connection_state;
extern volatile uint32_t g_esp8266_tcp_control_rx_overflow_count;
extern volatile uint32_t g_esp8266_tcp_control_tx_queue_full_count;
extern volatile uint32_t g_esp8266_tcp_control_uart_error_count;
extern volatile uint32_t g_esp8266_tcp_control_latency_last_ms;
extern volatile uint32_t g_esp8266_tcp_control_latency_max_ms;
extern volatile uint32_t g_esp8266_tcp_control_uart_baudrate;
extern volatile esp8266_status_t g_esp8266_tcp_control_baud_switch_status;

extern volatile esp8266_status_t g_esp8266_tcp_control_init_status;
extern volatile esp8266_status_t g_esp8266_tcp_control_at_status;
extern volatile esp8266_status_t g_esp8266_tcp_control_cwmode_status;
extern volatile esp8266_status_t g_esp8266_tcp_control_cwsap_status;
extern volatile esp8266_status_t g_esp8266_tcp_control_cwjap_status;
extern volatile esp8266_status_t g_esp8266_tcp_control_cipmux_status;
extern volatile esp8266_status_t g_esp8266_tcp_control_cipserver_status;
extern volatile esp8266_status_t g_esp8266_tcp_control_cifsr_status;
extern volatile esp8266_status_t g_esp8266_tcp_control_last_send_status;

extern volatile int32_t g_esp8266_tcp_control_last_link_id;
extern volatile int32_t g_esp8266_tcp_control_active_link_id;
extern volatile char g_esp8266_tcp_control_last_cmd[ESP8266_TCP_CONTROL_DEMO_PAYLOAD_MAX + 1U];
extern volatile char g_esp8266_tcp_control_last_response[ESP8266_TCP_CONTROL_DEMO_PAYLOAD_MAX + 1U];
extern volatile char g_esp8266_tcp_control_last_at_error[ESP8266_TCP_CONTROL_DEMO_PAYLOAD_MAX + 1U];
extern volatile char g_esp8266_tcp_control_ip_info[160];

void esp8266_tcp_control_demo_run(UART_HandleTypeDef *huart);

#ifdef __cplusplus
}
#endif

#endif /* __ESP8266_TCP_CONTROL_DEMO_H */
