#include "lua_service.h"

#include "lua_engine.h"

#define LUA_THREAD_STACK_SIZE  (8U * 1024U)
#define LUA_THREAD_PRIORITY    15U

static TX_THREAD s_lua_thread;
static ULONG s_lua_thread_stack[LUA_THREAD_STACK_SIZE / sizeof(ULONG)];

static VOID lua_thread_entry(ULONG id)
{
    TX_PARAMETER_NOT_USED(id);

    (void)lua_engine_run_builtin_script();

    while (1) {
        lua_engine_refresh_heap_stats();
        tx_thread_sleep(100U);
    }
}

UINT lua_service_start(void)
{
    return tx_thread_create(&s_lua_thread,
                            "Lua Script Thread",
                            lua_thread_entry,
                            0,
                            s_lua_thread_stack,
                            sizeof(s_lua_thread_stack),
                            LUA_THREAD_PRIORITY,
                            LUA_THREAD_PRIORITY,
                            TX_NO_TIME_SLICE,
                            TX_AUTO_START);
}
