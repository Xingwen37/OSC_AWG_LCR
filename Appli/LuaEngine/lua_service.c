#include "lua_service.h"

#include <string.h>

#include "lua_shell.h"

#define LUA_THREAD_STACK_SIZE     (8U * 1024U)
#define LUA_THREAD_PRIORITY       15U
#define LUA_EVENT_RUN_FILE        0x00000001UL
#define LUA_EVENT_RUN_BUILTIN     0x00000002UL

static TX_THREAD s_lua_thread;
static TX_EVENT_FLAGS_GROUP s_lua_events;
static TX_MUTEX s_lua_request_mutex;
static ULONG s_lua_thread_stack[LUA_THREAD_STACK_SIZE / sizeof(ULONG)];
static char s_lua_requested_path[sizeof(g_lua_source_path)];
static UINT s_lua_service_started;
static UINT s_lua_request_pending;

static int lua_service_is_busy(void)
{
    return (g_lua_status == LUA_ENGINE_STATUS_LOADING) || (g_lua_status == LUA_ENGINE_STATUS_RUNNING);
}

static void lua_service_copy_path(char *dst, size_t dst_size, const char *src)
{
    if ((dst == NULL) || (dst_size == 0U)) {
        return;
    }

    if ((src == NULL) || (src[0] == '\0')) {
        src = LUA_ENGINE_DEFAULT_SCRIPT_PATH;
    }

    size_t len = strlen(src);
    if (len >= dst_size) {
        len = dst_size - 1U;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static UINT lua_service_post_run_file(const char *path)
{
    UINT status;

    if (s_lua_service_started == 0U) {
        return TX_NOT_AVAILABLE;
    }

    status = tx_mutex_get(&s_lua_request_mutex, TX_WAIT_FOREVER);
    if (status != TX_SUCCESS) {
        return status;
    }

    if (lua_service_is_busy() || (s_lua_request_pending != 0U)) {
        (void)tx_mutex_put(&s_lua_request_mutex);
        return TX_NOT_AVAILABLE;
    }

    lua_service_copy_path(s_lua_requested_path, sizeof(s_lua_requested_path), path);
    s_lua_request_pending = 1U;
    status = tx_event_flags_set(&s_lua_events, LUA_EVENT_RUN_FILE, TX_OR);
    if (status != TX_SUCCESS) {
        s_lua_request_pending = 0U;
    }
    (void)tx_mutex_put(&s_lua_request_mutex);

    return status;
}

static VOID lua_thread_entry(ULONG id)
{
    ULONG flags;
    char path[sizeof(s_lua_requested_path)];

    TX_PARAMETER_NOT_USED(id);

    if (lua_engine_run_file(LUA_ENGINE_DEFAULT_SCRIPT_PATH) == LUA_ENGINE_STATUS_FS_ERROR) {
        (void)lua_engine_run_builtin_script();
    }

    while (1) {
        lua_engine_refresh_heap_stats();

        flags = 0UL;
        (void)tx_event_flags_get(&s_lua_events,
                                  LUA_EVENT_RUN_FILE | LUA_EVENT_RUN_BUILTIN,
                                  TX_OR_CLEAR,
                                  &flags,
                                  TX_WAIT_FOREVER);

        if ((flags & LUA_EVENT_RUN_BUILTIN) != 0UL) {
            if (tx_mutex_get(&s_lua_request_mutex, TX_WAIT_FOREVER) == TX_SUCCESS) {
                s_lua_request_pending = 0U;
                (void)tx_mutex_put(&s_lua_request_mutex);
            }
            (void)lua_engine_run_builtin_script();
        } else if ((flags & LUA_EVENT_RUN_FILE) != 0UL) {
            path[0] = '\0';
            if (tx_mutex_get(&s_lua_request_mutex, TX_WAIT_FOREVER) == TX_SUCCESS) {
                lua_service_copy_path(path, sizeof(path), s_lua_requested_path);
                s_lua_request_pending = 0U;
                (void)tx_mutex_put(&s_lua_request_mutex);
            }
            (void)lua_engine_run_file(path);
        }
    }
}

UINT lua_service_start(void)
{
    UINT status;

    status = tx_event_flags_create(&s_lua_events, "Lua Events");
    if (status != TX_SUCCESS) {
        return status;
    }

    status = tx_mutex_create(&s_lua_request_mutex, "Lua Request Mutex", TX_NO_INHERIT);
    if (status != TX_SUCCESS) {
        (void)tx_event_flags_delete(&s_lua_events);
        return status;
    }

    lua_service_copy_path(s_lua_requested_path, sizeof(s_lua_requested_path), LUA_ENGINE_DEFAULT_SCRIPT_PATH);

    status = tx_thread_create(&s_lua_thread,
                              "Lua Script Thread",
                              lua_thread_entry,
                              0,
                              s_lua_thread_stack,
                              sizeof(s_lua_thread_stack),
                              LUA_THREAD_PRIORITY,
                              LUA_THREAD_PRIORITY,
                              TX_NO_TIME_SLICE,
                              TX_AUTO_START);
    if (status != TX_SUCCESS) {
        (void)tx_mutex_delete(&s_lua_request_mutex);
        (void)tx_event_flags_delete(&s_lua_events);
        return status;
    }

    s_lua_service_started = 1U;
    return lua_shell_start();
}

UINT lua_service_run_file(const char *path)
{
    return lua_service_post_run_file(path);
}

UINT lua_service_run_default_file(void)
{
    return lua_service_post_run_file(LUA_ENGINE_DEFAULT_SCRIPT_PATH);
}

UINT lua_service_run_builtin_self_test(void)
{
    UINT status;

    if (s_lua_service_started == 0U) {
        return TX_NOT_AVAILABLE;
    }

    status = tx_mutex_get(&s_lua_request_mutex, TX_WAIT_FOREVER);
    if (status != TX_SUCCESS) {
        return status;
    }

    if (lua_service_is_busy() || (s_lua_request_pending != 0U)) {
        (void)tx_mutex_put(&s_lua_request_mutex);
        return TX_NOT_AVAILABLE;
    }

    s_lua_request_pending = 1U;
    status = tx_event_flags_set(&s_lua_events, LUA_EVENT_RUN_BUILTIN, TX_OR);
    if (status != TX_SUCCESS) {
        s_lua_request_pending = 0U;
    }
    (void)tx_mutex_put(&s_lua_request_mutex);

    return status;
}

void lua_service_request_stop(void)
{
    lua_engine_request_stop();
}

void lua_service_get_stats(lua_engine_stats_t *stats)
{
    lua_engine_get_stats(stats);
}
