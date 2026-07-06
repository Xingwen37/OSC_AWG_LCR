#ifndef LUA_ENGINE_H
#define LUA_ENGINE_H

#include <stdint.h>

#include "lua.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LUA_ENGINE_STATUS_IDLE = 0,
    LUA_ENGINE_STATUS_LOADING,
    LUA_ENGINE_STATUS_RUNNING,
    LUA_ENGINE_STATUS_OK,
    LUA_ENGINE_STATUS_LOAD_ERROR,
    LUA_ENGINE_STATUS_RUNTIME_ERROR,
    LUA_ENGINE_STATUS_MEMORY_ERROR,
    LUA_ENGINE_STATUS_TIMEOUT,
    LUA_ENGINE_STATUS_STOPPED,
    LUA_ENGINE_STATUS_FS_ERROR,
} lua_engine_status_t;

#define LUA_ENGINE_DEFAULT_SCRIPT_PATH  "1:/lua/main.lua"
#define LUA_ENGINE_LOG_RING_SIZE        1024U
#define LUA_ENGINE_HISTORY_DEPTH        8U

typedef struct {
    lua_engine_status_t status;
    uint32_t run_count;
    uint32_t heap_used;
    uint32_t heap_free;
    uint32_t heap_max_used;
    uint32_t log_write_pos;
    uint32_t log_dropped;
    char last_error[256];
    char last_output[256];
    char source_path[96];
} lua_engine_stats_t;

typedef struct {
    uint32_t sequence;
    lua_engine_status_t status;
    uint32_t start_ms;
    uint32_t elapsed_ms;
    uint32_t heap_max_used;
    char source_path[96];
    char error[96];
} lua_engine_history_record_t;

typedef struct {
    uint32_t write_pos;
    uint32_t dropped;
    uint32_t capacity;
} lua_engine_log_stats_t;

extern volatile lua_engine_status_t g_lua_status;
extern volatile uint32_t g_lua_run_count;
extern volatile uint32_t g_lua_heap_used;
extern volatile uint32_t g_lua_heap_free;
extern volatile uint32_t g_lua_heap_max_used;
extern volatile uint32_t g_lua_log_write_pos;
extern volatile uint32_t g_lua_log_dropped;
extern volatile char g_lua_last_error[256];
extern volatile char g_lua_last_output[256];
extern volatile char g_lua_source_path[96];
extern volatile char g_lua_log_ring[LUA_ENGINE_LOG_RING_SIZE];

lua_engine_status_t lua_engine_run_builtin_script(void);
lua_engine_status_t lua_engine_run_file(const char *path);
lua_engine_status_t lua_engine_run_file_ex(const char *path, uint32_t timeout_ms);
void lua_engine_request_stop(void);
void lua_engine_clear_stop_request(void);
void lua_engine_refresh_heap_stats(void);
void lua_engine_log_write(const char *text, uint32_t len);
void lua_engine_log_clear(void);
void lua_engine_get_log_stats(lua_engine_log_stats_t *stats);
int lua_engine_raise_if_timed_out(lua_State *L);
void lua_engine_get_stats(lua_engine_stats_t *stats);
uint32_t lua_engine_get_history_count(void);
int lua_engine_get_history(uint32_t index, lua_engine_history_record_t *record);
const char *lua_engine_status_text(lua_engine_status_t status);

#ifdef __cplusplus
}
#endif

#endif /* LUA_ENGINE_H */
