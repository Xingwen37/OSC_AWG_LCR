#ifndef __ESP8266_TCP_SERVER_TEST_H
#define __ESP8266_TCP_SERVER_TEST_H

#include "esp8266.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ESP8266_TCP_TEST_MODE_AP  1
#define ESP8266_TCP_TEST_MODE_STA 2

#ifndef ESP8266_TCP_TEST_MODE
#define ESP8266_TCP_TEST_MODE ESP8266_TCP_TEST_MODE_AP
#endif

#ifndef ESP8266_TCP_TEST_STA_SSID
#define ESP8266_TCP_TEST_STA_SSID ""
#endif

#ifndef ESP8266_TCP_TEST_STA_PASSWORD
#define ESP8266_TCP_TEST_STA_PASSWORD ""
#endif

#define ESP8266_TCP_TEST_AP_SSID       "OSC_AWG_LCR"
#define ESP8266_TCP_TEST_AP_PASSWORD   "12345678"
#define ESP8266_TCP_TEST_AP_CHANNEL    5U
#define ESP8266_TCP_TEST_AP_ENCRYPTION 3U
#define ESP8266_TCP_TEST_PORT          5000U
#define ESP8266_TCP_TEST_PAYLOAD_MAX 128U

extern volatile uint32_t g_esp8266_tcp_test_done;
extern volatile uint32_t g_esp8266_tcp_server_ready;
extern volatile uint32_t g_esp8266_tcp_loop_running;
extern volatile uint32_t g_esp8266_tcp_echo_count;
extern volatile uint32_t g_esp8266_tcp_parse_error_count;
extern volatile uint32_t g_esp8266_tcp_mode;

extern volatile esp8266_status_t g_esp8266_tcp_init_status;
extern volatile esp8266_status_t g_esp8266_tcp_at_status;
extern volatile esp8266_status_t g_esp8266_tcp_ate0_status;
extern volatile esp8266_status_t g_esp8266_tcp_cwmode_status;
extern volatile esp8266_status_t g_esp8266_tcp_cwsap_status;
extern volatile esp8266_status_t g_esp8266_tcp_cwjap_status;
extern volatile esp8266_status_t g_esp8266_tcp_cipmux_status;
extern volatile esp8266_status_t g_esp8266_tcp_cipserver_status;
extern volatile esp8266_status_t g_esp8266_tcp_cifsr_status;
extern volatile esp8266_status_t g_esp8266_tcp_last_send_status;

extern volatile int32_t g_esp8266_tcp_last_link_id;
extern volatile uint32_t g_esp8266_tcp_last_rx_len;
extern volatile char g_esp8266_tcp_last_rx[ESP8266_TCP_TEST_PAYLOAD_MAX + 1U];
extern volatile char g_esp8266_tcp_ip_info[160];

void esp8266_tcp_server_startup_test(UART_HandleTypeDef *huart);

#ifdef __cplusplus
}
#endif

#endif
