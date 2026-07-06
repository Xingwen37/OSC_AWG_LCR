#ifndef LUA_SHELL_H
#define LUA_SHELL_H

#include "tx_api.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

UINT lua_shell_start(void);
void lua_shell_rx_byte_from_isr(uint8_t ch);
void lua_shell_usart1_irq_handler(void);

extern volatile uint32_t g_lua_shell_rx_count;
extern volatile uint32_t g_lua_shell_rx_overflow_count;
extern volatile uint32_t g_lua_shell_line_count;
extern volatile char g_lua_shell_last_line[128];

#ifdef __cplusplus
}
#endif

#endif /* LUA_SHELL_H */
