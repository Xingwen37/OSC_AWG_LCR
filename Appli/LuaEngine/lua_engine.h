#ifndef LUA_ENGINE_H
#define LUA_ENGINE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LUA_ENGINE_STATUS_IDLE = 0,
    LUA_ENGINE_STATUS_RUNNING,
    LUA_ENGINE_STATUS_OK,
    LUA_ENGINE_STATUS_LOAD_ERROR,
    LUA_ENGINE_STATUS_RUNTIME_ERROR,
    LUA_ENGINE_STATUS_MEMORY_ERROR,
    LUA_ENGINE_STATUS_TIMEOUT,
} lua_engine_status_t;

extern volatile lua_engine_status_t g_lua_status;
extern volatile uint32_t g_lua_run_count;
extern volatile uint32_t g_lua_heap_used;
extern volatile uint32_t g_lua_heap_free;
extern volatile uint32_t g_lua_heap_max_used;
extern volatile char g_lua_last_error[256];
extern volatile char g_lua_last_output[256];

lua_engine_status_t lua_engine_run_builtin_script(void);
void lua_engine_refresh_heap_stats(void);

#ifdef __cplusplus
}
#endif

#endif /* LUA_ENGINE_H */
