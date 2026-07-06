#ifndef __ESP8266_LUA_SERVICE_H
#define __ESP8266_LUA_SERVICE_H

#include "esp8266.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ESP8266_LUA_SERVICE_AP_SSID       "OSC_AWG_LCR"
#define ESP8266_LUA_SERVICE_AP_PASSWORD   "12345678"
#define ESP8266_LUA_SERVICE_AP_CHANNEL    5U
#define ESP8266_LUA_SERVICE_AP_ENCRYPTION 3U
#define ESP8266_LUA_SERVICE_PORT          5000U
#define ESP8266_LUA_SERVICE_UPLOAD_CHUNK  256U

#define ESP8266_LUA_SERVICE_MODE_AP  1
#define ESP8266_LUA_SERVICE_MODE_STA 2

#ifndef ESP8266_TCP_TEST_MODE
#define ESP8266_TCP_TEST_MODE ESP8266_LUA_SERVICE_MODE_STA
#endif

#ifndef ESP8266_TCP_TEST_STA_SSID
#define ESP8266_TCP_TEST_STA_SSID ""
#endif

#ifndef ESP8266_TCP_TEST_STA_PASSWORD
#define ESP8266_TCP_TEST_STA_PASSWORD ""
#endif

extern volatile uint32_t g_esp8266_lua_service_ready;
extern volatile uint32_t g_esp8266_lua_service_loop_running;
extern volatile uint32_t g_esp8266_lua_service_rx_count;
extern volatile uint32_t g_esp8266_lua_service_tx_count;
extern volatile uint32_t g_esp8266_lua_service_bad_cmd_count;
extern volatile uint32_t g_esp8266_lua_service_parse_error_count;
extern volatile uint32_t g_esp8266_lua_service_upload_count;
extern volatile uint32_t g_esp8266_lua_service_upload_error_count;
extern volatile uint32_t g_esp8266_lua_service_rx_overflow_count;
extern volatile uint32_t g_esp8266_lua_service_tx_queue_full_count;
extern volatile uint32_t g_esp8266_lua_service_uart_error_count;
extern volatile uint32_t g_esp8266_lua_service_uart_baudrate;
extern volatile uint32_t g_esp8266_lua_service_mode;
extern volatile uint32_t g_esp8266_lua_service_phase;
extern volatile uint32_t g_esp8266_lua_service_connection_state;
extern volatile esp8266_status_t g_esp8266_lua_service_init_status;
extern volatile esp8266_status_t g_esp8266_lua_service_at_status;
extern volatile esp8266_status_t g_esp8266_lua_service_cwmode_status;
extern volatile esp8266_status_t g_esp8266_lua_service_cwjap_status;
extern volatile esp8266_status_t g_esp8266_lua_service_cipmux_status;
extern volatile esp8266_status_t g_esp8266_lua_service_cipserver_status;
extern volatile esp8266_status_t g_esp8266_lua_service_cifsr_status;
extern volatile esp8266_status_t g_esp8266_lua_service_last_send_status;
extern volatile int32_t g_esp8266_lua_service_active_link_id;
extern volatile char g_esp8266_lua_service_last_cmd[160];
extern volatile char g_esp8266_lua_service_last_response[256];
extern volatile char g_esp8266_lua_service_last_at_error[160];
extern volatile char g_esp8266_lua_service_ip_info[160];

void esp8266_lua_service_run(UART_HandleTypeDef *huart);

#ifdef __cplusplus
}
#endif

#endif /* __ESP8266_LUA_SERVICE_H */
