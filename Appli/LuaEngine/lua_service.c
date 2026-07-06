#include "lua_service.h"

#include <string.h>

#include "lua_config.h"
#include "lua_shell.h"
#include "lua_time.h"

#define LUA_THREAD_STACK_SIZE     (8U * 1024U)
#define LUA_THREAD_PRIORITY       15U
#define LUA_EVENT_RUN_FILE        0x00000001UL
#define LUA_EVENT_RUN_BUILTIN     0x00000002UL

static TX_THREAD s_lua_thread;
static TX_EVENT_FLAGS_GROUP s_lua_events;
static TX_MUTEX s_lua_request_mutex;
static ULONG s_lua_thread_stack[LUA_THREAD_STACK_SIZE / sizeof(ULONG)];
static char s_lua_requested_path[sizeof(g_lua_source_path)];
static char s_lua_next_path[sizeof(g_lua_source_path)];
static uint32_t s_lua_requested_timeout_ms;
static uint32_t s_lua_next_timeout_ms;
static UINT s_lua_service_started;
static UINT s_lua_request_pending;
static UINT s_lua_next_pending;
static lua_config_t s_lua_config;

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

static UINT lua_service_post_run_file(const char *path, uint32_t timeout_ms)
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
    s_lua_requested_timeout_ms = timeout_ms;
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
    uint32_t timeout_ms;
    lua_engine_status_t run_status;
    lua_config_status_t config_status;

    TX_PARAMETER_NOT_USED(id);

    lua_time_init();

    if (tx_mutex_get(&s_lua_request_mutex, TX_WAIT_FOREVER) == TX_SUCCESS) {
        config_status = lua_config_load(&s_lua_config);
        (void)tx_mutex_put(&s_lua_request_mutex);
    } else {
        lua_config_defaults(&s_lua_config);
        config_status = LUA_CONFIG_STATUS_FS_ERROR;
    }
    if (((config_status == LUA_CONFIG_STATUS_MISSING) || (config_status == LUA_CONFIG_STATUS_LOADED)) &&
        s_lua_config.autorun &&
        (lua_engine_run_file_ex(s_lua_config.default_script, s_lua_config.timeout_ms) == LUA_ENGINE_STATUS_FS_ERROR) &&
        (config_status == LUA_CONFIG_STATUS_MISSING)) {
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
            run_status = lua_engine_run_builtin_script();
        } else if ((flags & LUA_EVENT_RUN_FILE) != 0UL) {
            path[0] = '\0';
            timeout_ms = 0U;
            if (tx_mutex_get(&s_lua_request_mutex, TX_WAIT_FOREVER) == TX_SUCCESS) {
                lua_service_copy_path(path, sizeof(path), s_lua_requested_path);
                timeout_ms = s_lua_requested_timeout_ms;
                s_lua_requested_timeout_ms = 0U;
                s_lua_request_pending = 0U;
                (void)tx_mutex_put(&s_lua_request_mutex);
            }
            run_status = lua_engine_run_file_ex(path, timeout_ms);
        } else {
            run_status = LUA_ENGINE_STATUS_IDLE;
        }

        if (run_status != LUA_ENGINE_STATUS_OK) {
            if (tx_mutex_get(&s_lua_request_mutex, TX_WAIT_FOREVER) == TX_SUCCESS) {
                s_lua_next_pending = 0U;
                s_lua_next_timeout_ms = 0U;
                s_lua_next_path[0] = '\0';
                (void)tx_mutex_put(&s_lua_request_mutex);
            }
        }

        while (run_status == LUA_ENGINE_STATUS_OK) {
            path[0] = '\0';
            timeout_ms = 0U;
            if (tx_mutex_get(&s_lua_request_mutex, TX_WAIT_FOREVER) == TX_SUCCESS) {
                if (s_lua_next_pending != 0U) {
                    lua_service_copy_path(path, sizeof(path), s_lua_next_path);
                    timeout_ms = s_lua_next_timeout_ms;
                    s_lua_next_pending = 0U;
                    s_lua_next_timeout_ms = 0U;
                }
                (void)tx_mutex_put(&s_lua_request_mutex);
            }
            if (path[0] == '\0') {
                break;
            }
            run_status = lua_engine_run_file_ex(path, timeout_ms);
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
    s_lua_next_path[0] = '\0';
    lua_config_defaults(&s_lua_config);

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
    return lua_service_post_run_file(path, 0U);
}

UINT lua_service_run_file_ex(const char *path, uint32_t timeout_ms)
{
    return lua_service_post_run_file(path, timeout_ms);
}

UINT lua_service_run_default_file(void)
{
    return lua_service_post_run_file(LUA_ENGINE_DEFAULT_SCRIPT_PATH, 0U);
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

uint32_t lua_service_get_history_count(void)
{
    return lua_engine_get_history_count();
}

int lua_service_get_history(uint32_t index, lua_engine_history_record_t *record)
{
    return lua_engine_get_history(index, record);
}

void lua_service_get_config(lua_config_t *config)
{
    if (config == NULL) {
        return;
    }

    if (tx_mutex_get(&s_lua_request_mutex, TX_WAIT_FOREVER) == TX_SUCCESS) {
        *config = s_lua_config;
        (void)tx_mutex_put(&s_lua_request_mutex);
    } else {
        lua_config_defaults(config);
        config->status = LUA_CONFIG_STATUS_FS_ERROR;
    }
}

FRESULT lua_service_set_autorun(bool enabled)
{
    FRESULT res;

    if (tx_mutex_get(&s_lua_request_mutex, TX_WAIT_FOREVER) != TX_SUCCESS) {
        return FR_TIMEOUT;
    }

    s_lua_config.autorun = enabled;
    res = lua_config_save(&s_lua_config);
    if (res == FR_OK) {
        s_lua_config.status = LUA_CONFIG_STATUS_LOADED;
        s_lua_config.error[0] = '\0';
    }

    (void)tx_mutex_put(&s_lua_request_mutex);
    return res;
}

FRESULT lua_service_set_default_script(const char *path)
{
    FRESULT res;

    if ((path == NULL) || (path[0] == '\0')) {
        return FR_INVALID_PARAMETER;
    }

    if (tx_mutex_get(&s_lua_request_mutex, TX_WAIT_FOREVER) != TX_SUCCESS) {
        return FR_TIMEOUT;
    }

    lua_service_copy_path(s_lua_config.default_script, sizeof(s_lua_config.default_script), path);
    res = lua_config_save(&s_lua_config);
    if (res == FR_OK) {
        s_lua_config.status = LUA_CONFIG_STATUS_LOADED;
        s_lua_config.error[0] = '\0';
    }

    (void)tx_mutex_put(&s_lua_request_mutex);
    return res;
}

UINT lua_service_request_run_next(const char *path, uint32_t timeout_ms)
{
    UINT status;

    if ((path == NULL) || (path[0] == '\0')) {
        return TX_PTR_ERROR;
    }

    status = tx_mutex_get(&s_lua_request_mutex, TX_WAIT_FOREVER);
    if (status != TX_SUCCESS) {
        return status;
    }

    lua_service_copy_path(s_lua_next_path, sizeof(s_lua_next_path), path);
    s_lua_next_timeout_ms = timeout_ms;
    s_lua_next_pending = 1U;
    (void)tx_mutex_put(&s_lua_request_mutex);
    return TX_SUCCESS;
}
