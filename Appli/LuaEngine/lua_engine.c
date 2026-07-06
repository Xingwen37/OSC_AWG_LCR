#include "lua_engine.h"

#include <stddef.h>
#include <string.h>

#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
#include "lua_bindings_mcu.h"
#include "lua_heap.h"

#define LUA_ENGINE_HOOK_INSTRUCTION_COUNT 10000
#define LUA_ENGINE_MAX_HOOKS              2000U

volatile lua_engine_status_t g_lua_status = LUA_ENGINE_STATUS_IDLE;
volatile uint32_t g_lua_run_count;
volatile uint32_t g_lua_heap_used;
volatile uint32_t g_lua_heap_free;
volatile uint32_t g_lua_heap_max_used;
volatile char g_lua_last_error[256];
volatile char g_lua_last_output[256];

static uint32_t s_hook_count;

static const char s_builtin_script[] =
    "print('Lua 5.4.8 startup script')\n"
    "print('ticks', mcu.ticks())\n"
    "for i = 1, 4 do\n"
    "  led.toggle(0)\n"
    "  led.toggle(1)\n"
    "  print('lua blink', i)\n"
    "  mcu.sleep_ms(250)\n"
    "end\n"
    "led.set(0, true)\n"
    "led.set(1, false)\n"
    "print('Lua script done')\n";

static void copy_error(const char *text)
{
    if (text == NULL) {
        text = "unknown Lua error";
    }
    size_t len = strlen(text);
    if (len >= sizeof(g_lua_last_error)) {
        len = sizeof(g_lua_last_error) - 1U;
    }
    memcpy((void *)g_lua_last_error, text, len);
    g_lua_last_error[len] = '\0';
}

static int lua_traceback(lua_State *L)
{
    const char *msg = lua_tostring(L, 1);
    if (msg != NULL) {
        luaL_traceback(L, L, msg, 1);
    } else if (!lua_isnoneornil(L, 1)) {
        if (!luaL_callmeta(L, 1, "__tostring")) {
            lua_pushliteral(L, "(error object is not a string)");
        }
    }
    return 1;
}

static void lua_timeout_hook(lua_State *L, lua_Debug *ar)
{
    (void)ar;
    s_hook_count++;
    if (s_hook_count > LUA_ENGINE_MAX_HOOKS) {
        g_lua_status = LUA_ENGINE_STATUS_TIMEOUT;
        luaL_error(L, "Lua instruction budget exceeded");
    }
}

static void open_safe_libs(lua_State *L)
{
    luaL_requiref(L, "_G", luaopen_base, 1);
    lua_pop(L, 1);
    luaL_requiref(L, LUA_TABLIBNAME, luaopen_table, 1);
    lua_pop(L, 1);
    luaL_requiref(L, LUA_STRLIBNAME, luaopen_string, 1);
    lua_pop(L, 1);
    luaL_requiref(L, LUA_COLIBNAME, luaopen_coroutine, 1);
    lua_pop(L, 1);

    lua_pushnil(L);
    lua_setglobal(L, "dofile");
    lua_pushnil(L);
    lua_setglobal(L, "loadfile");
}

void lua_engine_refresh_heap_stats(void)
{
    g_lua_heap_used = (uint32_t)lua_heap_used();
    g_lua_heap_free = (uint32_t)lua_heap_free();
    g_lua_heap_max_used = (uint32_t)lua_heap_max_used();
}

lua_engine_status_t lua_engine_run_builtin_script(void)
{
    lua_State *L;
    int status;

    g_lua_status = LUA_ENGINE_STATUS_RUNNING;
    g_lua_last_error[0] = '\0';
    g_lua_last_output[0] = '\0';
    s_hook_count = 0U;

    lua_heap_init();
    L = lua_newstate(lua_heap_alloc, NULL);
    if (L == NULL) {
        g_lua_status = LUA_ENGINE_STATUS_MEMORY_ERROR;
        copy_error("lua_newstate failed");
        lua_engine_refresh_heap_stats();
        return g_lua_status;
    }

    open_safe_libs(L);
    lua_bindings_mcu_register(L);
    lua_sethook(L, lua_timeout_hook, LUA_MASKCOUNT, LUA_ENGINE_HOOK_INSTRUCTION_COUNT);

    status = luaL_loadbufferx(L, s_builtin_script, sizeof(s_builtin_script) - 1U, "builtin", "t");
    if (status != LUA_OK) {
        g_lua_status = LUA_ENGINE_STATUS_LOAD_ERROR;
        copy_error(lua_tostring(L, -1));
        lua_close(L);
        lua_engine_refresh_heap_stats();
        return g_lua_status;
    }

    lua_pushcfunction(L, lua_traceback);
    lua_insert(L, -2);
    status = lua_pcall(L, 0, 0, -2);
    if (status != LUA_OK) {
        if (g_lua_status != LUA_ENGINE_STATUS_TIMEOUT) {
            g_lua_status = LUA_ENGINE_STATUS_RUNTIME_ERROR;
        }
        copy_error(lua_tostring(L, -1));
        lua_close(L);
        lua_engine_refresh_heap_stats();
        return g_lua_status;
    }

    lua_close(L);
    g_lua_run_count++;
    g_lua_status = LUA_ENGINE_STATUS_OK;
    lua_engine_refresh_heap_stats();

    return g_lua_status;
}
