#include "lua_bindings_mcu.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lauxlib.h"
#include "lua_engine.h"
#include "lualib.h"
#include "led.h"
#include "tx_api.h"
#include "usart.h"

static void lua_uart_write(const char *text, size_t len)
{
    if ((text == NULL) || (len == 0U)) {
        return;
    }

    size_t copy_len = (len < (sizeof(g_lua_last_output) - 1U)) ? len : (sizeof(g_lua_last_output) - 1U);
    memcpy((void *)g_lua_last_output, text, copy_len);
    g_lua_last_output[copy_len] = '\0';
    lua_engine_log_write(text, (uint32_t)len);

    if (len > 0xFFFFU) {
        len = 0xFFFFU;
    }
    (void)HAL_UART_Transmit(&huart1, (uint8_t *)text, (uint16_t)len, 0xFFFFU);
}

static int lua_mcu_print(lua_State *L)
{
    int n = lua_gettop(L);
    char num_buf[48];

    for (int i = 1; i <= n; i++) {
        int type = lua_type(L, i);

        if (type == LUA_TSTRING) {
            size_t len;
            const char *text = lua_tolstring(L, i, &len);
            lua_uart_write(text, len);
        } else if (type == LUA_TNUMBER) {
            int len;
            if (lua_isinteger(L, i)) {
                len = snprintf(num_buf, sizeof(num_buf), "%ld", (long)lua_tointeger(L, i));
            } else {
                len = snprintf(num_buf, sizeof(num_buf), "%.7g", (double)lua_tonumber(L, i));
            }
            if (len > 0) {
                size_t out_len = (size_t)len;
                if (out_len >= sizeof(num_buf)) {
                    out_len = sizeof(num_buf) - 1U;
                }
                lua_uart_write(num_buf, out_len);
            }
        } else if (type == LUA_TBOOLEAN) {
            if (lua_toboolean(L, i)) {
                lua_uart_write("true", 4U);
            } else {
                lua_uart_write("false", 5U);
            }
        } else if (type == LUA_TNIL) {
            lua_uart_write("nil", 3U);
        } else {
            const char *name = luaL_typename(L, i);
            lua_uart_write(name, strlen(name));
        }

        if (i < n) {
            lua_uart_write("\t", 1U);
        }
    }
    lua_uart_write("\r\n", 2U);

    return 0;
}

static int lua_mcu_sleep_ms(lua_State *L)
{
    lua_Integer ms = luaL_checkinteger(L, 1);
    if (ms < 0) {
        return luaL_error(L, "sleep_ms expects a non-negative delay");
    }

    ULONG ticks = ((ULONG)ms * TX_TIMER_TICKS_PER_SECOND + 999UL) / 1000UL;
    if ((ms > 0) && (ticks == 0UL)) {
        ticks = 1UL;
    }
    tx_thread_sleep(ticks);
    (void)lua_engine_raise_if_timed_out(L);
    return 0;
}

static int lua_mcu_ticks(lua_State *L)
{
    lua_pushinteger(L, (lua_Integer)tx_time_get());
    return 1;
}

static int lua_led_set(lua_State *L)
{
    lua_Integer index = luaL_checkinteger(L, 1);
    int enabled = lua_toboolean(L, 2);

    if (index == 0) {
        LED0(enabled ? 1 : 0);
    } else if (index == 1) {
        LED1(enabled ? 1 : 0);
    } else {
        return luaL_error(L, "LED index must be 0 or 1");
    }

    return 0;
}

static int lua_led_toggle(lua_State *L)
{
    lua_Integer index = luaL_checkinteger(L, 1);

    if (index == 0) {
        LED0_TOGGLE();
    } else if (index == 1) {
        LED1_TOGGLE();
    } else {
        return luaL_error(L, "LED index must be 0 or 1");
    }

    return 0;
}

void lua_bindings_mcu_register(lua_State *L)
{
    static const luaL_Reg mcu_funcs[] = {
        {"sleep_ms", lua_mcu_sleep_ms},
        {"ticks", lua_mcu_ticks},
        {NULL, NULL},
    };
    static const luaL_Reg led_funcs[] = {
        {"set", lua_led_set},
        {"toggle", lua_led_toggle},
        {NULL, NULL},
    };

    lua_pushcfunction(L, lua_mcu_print);
    lua_setglobal(L, "print");

    luaL_newlib(L, mcu_funcs);
    lua_setglobal(L, "mcu");

    luaL_newlib(L, led_funcs);
    lua_setglobal(L, "led");
}
