#ifndef __AIWB2_LUA_SERVICE_H
#define __AIWB2_LUA_SERVICE_H

#include "aiwb2.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AIWB2_LUA_SERVICE_AP_SSID       "OSC_AWG_LCR"
#define AIWB2_LUA_SERVICE_AP_PASSWORD   "12345678"
#define AIWB2_LUA_SERVICE_AP_CHANNEL    5U
#define AIWB2_LUA_SERVICE_AP_ENCRYPTION 3U
#define AIWB2_LUA_SERVICE_PORT          5000U
#define AIWB2_LUA_SERVICE_UPLOAD_CHUNK  256U

#define AIWB2_LUA_SERVICE_MODE_AP  1
#define AIWB2_LUA_SERVICE_MODE_STA 2

#ifndef AIWB2_TCP_TEST_MODE
#define AIWB2_TCP_TEST_MODE AIWB2_LUA_SERVICE_MODE_STA
#endif

#ifndef AIWB2_TCP_TEST_STA_SSID
#define AIWB2_TCP_TEST_STA_SSID ""
#endif

#ifndef AIWB2_TCP_TEST_STA_PASSWORD
#define AIWB2_TCP_TEST_STA_PASSWORD ""
#endif

extern volatile uint32_t g_aiwb2_lua_service_ready;
extern volatile uint32_t g_aiwb2_lua_service_loop_running;
extern volatile uint32_t g_aiwb2_lua_service_rx_count;
extern volatile uint32_t g_aiwb2_lua_service_tx_count;
extern volatile uint32_t g_aiwb2_lua_service_bad_cmd_count;
extern volatile uint32_t g_aiwb2_lua_service_parse_error_count;
extern volatile uint32_t g_aiwb2_lua_service_upload_count;
extern volatile uint32_t g_aiwb2_lua_service_upload_error_count;
extern volatile uint32_t g_aiwb2_lua_service_rx_overflow_count;
extern volatile uint32_t g_aiwb2_lua_service_tx_queue_full_count;
extern volatile uint32_t g_aiwb2_lua_service_uart_error_count;
extern volatile uint32_t g_aiwb2_lua_service_uart_baudrate;
extern volatile uint32_t g_aiwb2_lua_service_mode;
extern volatile uint32_t g_aiwb2_lua_service_phase;
extern volatile uint32_t g_aiwb2_lua_service_init_attempt;
extern volatile uint32_t g_aiwb2_lua_service_at_retry_count;
extern volatile uint32_t g_aiwb2_lua_service_connection_state;
extern volatile aiwb2_status_t g_aiwb2_lua_service_init_status;
extern volatile aiwb2_status_t g_aiwb2_lua_service_at_status;
extern volatile aiwb2_status_t g_aiwb2_lua_service_cwmode_status;
extern volatile aiwb2_status_t g_aiwb2_lua_service_cwjap_status;
extern volatile aiwb2_status_t g_aiwb2_lua_service_cipmux_status;
extern volatile aiwb2_status_t g_aiwb2_lua_service_cipserver_status;
extern volatile aiwb2_status_t g_aiwb2_lua_service_cifsr_status;
extern volatile aiwb2_status_t g_aiwb2_lua_service_last_send_status;
extern volatile int32_t g_aiwb2_lua_service_active_link_id;
extern volatile char g_aiwb2_lua_service_last_cmd[160];
extern volatile char g_aiwb2_lua_service_last_response[256];
extern volatile char g_aiwb2_lua_service_last_at_error[160];
extern volatile char g_aiwb2_lua_service_ip_info[160];
/* Parsed STA IP in dotted-quad form; empty string until WiFi is up. */
extern volatile char g_aiwb2_lua_service_sta_ip[16];

void aiwb2_lua_service_run(UART_HandleTypeDef *huart);

#ifdef __cplusplus
}
#endif

#endif /* __AIWB2_LUA_SERVICE_H */
