#include "lua_engine.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ff.h"
#include "fs_sdnand.h"
#include "lauxlib.h"
#include "lua.h"
#include "lua_bindings_awg.h"
#include "lua_bindings_lcr.h"
#include "lua_bindings_mcu.h"
#include "lua_bindings_osc.h"
#include "lua_bindings_script.h"
#include "lua_heap.h"
#include "lua_time.h"
#include "lualib.h"

#define LUA_ENGINE_HOOK_INSTRUCTION_COUNT 10000
#define LUA_ENGINE_MAX_HOOKS              2000U

volatile lua_engine_status_t g_lua_status = LUA_ENGINE_STATUS_IDLE;
volatile uint32_t g_lua_run_count;
volatile uint32_t g_lua_heap_used;
volatile uint32_t g_lua_heap_free;
volatile uint32_t g_lua_heap_max_used;
volatile uint32_t g_lua_log_write_pos;
volatile uint32_t g_lua_log_dropped;
volatile char g_lua_last_error[256];
volatile char g_lua_last_output[256];
volatile char g_lua_source_path[96];
volatile char g_lua_log_ring[LUA_ENGINE_LOG_RING_SIZE];

typedef struct {
    FIL file;
    FRESULT result;
    UINT bytes_read;
    char buffer[512];
} lua_file_reader_t;

static uint32_t s_hook_count;
static volatile uint32_t s_stop_requested;
static uint32_t s_run_start_ms;
static uint32_t s_run_timeout_ms;
static lua_engine_history_record_t s_lua_history[LUA_ENGINE_HISTORY_DEPTH];
static uint32_t s_lua_history_write_pos;
static uint32_t s_lua_history_count;

static const char s_builtin_script[] =
    "print('Lua 5.4.8 startup script')\n"
    "print('ticks', mcu.ticks())\n"
    "for i = 1, 4 do\n"
    "  led.toggle(0)\n"
    "  led.toggle(1)\n"
    "  print('lua blink', i)\n"
    "  mcu.sleep_ms(250)\n"
    "end\n"
    "local ac = awg.configure('ch1', { freq = 1000, vpp = 1.0, wave = 'sine', output = false })\n"
    "print('awg.configure', #ac, ac[1] and ac[1].seq or 0)\n"
    "local aw = awg.wait(ac[1].seq, 10)\n"
    "print('awg.wait', aw.state)\n"
    "local oc = osc.configure({ trigger_mode = 'auto', trigger_source = 'ch1', ch1 = { vscale = 1.0, coupling = 'dc' } })\n"
    "print('osc.configure', #oc, oc[1] and oc[1].seq or 0)\n"
    "local os = osc.single()\n"
    "print('osc.single', os.ok, os.seq)\n"
    "local ow = osc.wait(os.seq, 10)\n"
    "print('osc.wait', ow.state)\n"
    "local oa = osc.auto('ch1')\n"
    "print('osc.auto', oa.ok, oa.seq)\n"
    "local om = osc.measure('ch1', 'freq')\n"
    "print('osc.measure', om.ok, om.value)\n"
    "local lc = lcr.configure({ primary = 'c', freq = 1000, level = 1.0, equiv = 'series', enabled = true })\n"
    "print('lcr.configure', #lc, lc[1] and lc[1].seq or 0)\n"
    "local lw = lcr.wait(lc[1].seq, 10)\n"
    "print('lcr.wait', lw.state)\n"
    "local wr = lcr.write_result({ primary = 'c', primary_value = 47000, q = 6.3, d = 0.15, esr = 12.0, z = 66.0, theta = -89.0 })\n"
    "print('lcr.write_result', wr.ok, wr.primary, wr.primary_value)\n"
    "local lr = lcr.read()\n"
    "print('lcr.read', lr.ok, lr.primary, lr.primary_value)\n"
    "led.set(0, true)\n"
    "led.set(1, false)\n"
    "print('Lua script done')\n";

static void copy_string(char *dst, size_t dst_size, const char *src)
{
    if ((dst == NULL) || (dst_size == 0U)) {
        return;
    }

    if (src == NULL) {
        src = "";
    }

    size_t len = strlen(src);
    if (len >= dst_size) {
        len = dst_size - 1U;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static void copy_volatile_string(volatile char *dst, size_t dst_size, const char *src)
{
    copy_string((char *)dst, dst_size, src);
}

static void copy_error(const char *text)
{
    copy_volatile_string(g_lua_last_error, sizeof(g_lua_last_error), (text != NULL) ? text : "unknown Lua error");
}

static void copy_source_path(const char *path)
{
    copy_volatile_string(g_lua_source_path, sizeof(g_lua_source_path), path);
}

static void copy_error_summary(char *dst, size_t dst_size, const char *src)
{
    if ((dst == NULL) || (dst_size == 0U)) {
        return;
    }

    if (src == NULL) {
        src = "";
    }

    size_t len = 0U;
    while ((src[len] != '\0') && (src[len] != '\r') && (src[len] != '\n') && (len < (dst_size - 1U))) {
        dst[len] = src[len];
        len++;
    }
    dst[len] = '\0';
}

static void begin_run_timing(uint32_t timeout_ms)
{
    lua_time_init();
    s_run_start_ms = lua_time_ms();
    s_run_timeout_ms = timeout_ms;
}

static uint32_t current_run_elapsed_ms(void)
{
    return lua_time_ms() - s_run_start_ms;
}

static void record_history(lua_engine_status_t status)
{
    lua_engine_history_record_t *record = &s_lua_history[s_lua_history_write_pos % LUA_ENGINE_HISTORY_DEPTH];

    record->sequence = g_lua_run_count + 1U;
    record->status = status;
    record->start_ms = s_run_start_ms;
    record->elapsed_ms = current_run_elapsed_ms();
    record->heap_max_used = g_lua_heap_max_used;
    copy_string(record->source_path, sizeof(record->source_path), (const char *)g_lua_source_path);
    copy_error_summary(record->error, sizeof(record->error), (const char *)g_lua_last_error);

    s_lua_history_write_pos++;
    if (s_lua_history_count < LUA_ENGINE_HISTORY_DEPTH) {
        s_lua_history_count++;
    }
    g_lua_run_count++;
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

    if (s_stop_requested != 0U) {
        g_lua_status = LUA_ENGINE_STATUS_STOPPED;
        luaL_error(L, "Lua stop requested");
    }

    s_hook_count++;
    if (s_hook_count > LUA_ENGINE_MAX_HOOKS) {
        g_lua_status = LUA_ENGINE_STATUS_TIMEOUT;
        luaL_error(L, "Lua instruction budget exceeded");
    }

    (void)lua_engine_raise_if_timed_out(L);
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

static const char *lua_file_reader(lua_State *L, void *data, size_t *size)
{
    (void)L;
    lua_file_reader_t *reader = (lua_file_reader_t *)data;

    reader->result = f_read(&reader->file, reader->buffer, sizeof(reader->buffer), &reader->bytes_read);
    if ((reader->result != FR_OK) || (reader->bytes_read == 0U)) {
        *size = 0U;
        return NULL;
    }

    *size = (size_t)reader->bytes_read;
    return reader->buffer;
}

void lua_engine_refresh_heap_stats(void)
{
    g_lua_heap_used = (uint32_t)lua_heap_used();
    g_lua_heap_free = (uint32_t)lua_heap_free();
    g_lua_heap_max_used = (uint32_t)lua_heap_max_used();
}

void lua_engine_log_write(const char *text, uint32_t len)
{
    if ((text == NULL) || (len == 0U)) {
        return;
    }

    for (uint32_t i = 0U; i < len; i++) {
        uint32_t pos = g_lua_log_write_pos % LUA_ENGINE_LOG_RING_SIZE;
        g_lua_log_ring[pos] = text[i];
        g_lua_log_write_pos++;
        if (g_lua_log_write_pos > LUA_ENGINE_LOG_RING_SIZE) {
            g_lua_log_dropped++;
        }
    }
}

void lua_engine_log_clear(void)
{
    g_lua_log_write_pos = 0U;
    g_lua_log_dropped = 0U;
    memset((void *)g_lua_log_ring, 0, sizeof(g_lua_log_ring));
}

void lua_engine_get_log_stats(lua_engine_log_stats_t *stats)
{
    if (stats == NULL) {
        return;
    }

    stats->write_pos = g_lua_log_write_pos;
    stats->dropped = g_lua_log_dropped;
    stats->capacity = LUA_ENGINE_LOG_RING_SIZE;
}

int lua_engine_raise_if_timed_out(lua_State *L)
{
    if ((s_run_timeout_ms != 0U) && (current_run_elapsed_ms() >= s_run_timeout_ms)) {
        g_lua_status = LUA_ENGINE_STATUS_TIMEOUT;
        return luaL_error(L, "Lua wall-time timeout");
    }
    return 0;
}

void lua_engine_request_stop(void)
{
    s_stop_requested = 1U;
}

void lua_engine_clear_stop_request(void)
{
    s_stop_requested = 0U;
}

void lua_engine_get_stats(lua_engine_stats_t *stats)
{
    if (stats == NULL) {
        return;
    }

    stats->status = g_lua_status;
    stats->run_count = g_lua_run_count;
    stats->heap_used = g_lua_heap_used;
    stats->heap_free = g_lua_heap_free;
    stats->heap_max_used = g_lua_heap_max_used;
    stats->log_write_pos = g_lua_log_write_pos;
    stats->log_dropped = g_lua_log_dropped;
    copy_string(stats->last_error, sizeof(stats->last_error), (const char *)g_lua_last_error);
    copy_string(stats->last_output, sizeof(stats->last_output), (const char *)g_lua_last_output);
    copy_string(stats->source_path, sizeof(stats->source_path), (const char *)g_lua_source_path);
}

uint32_t lua_engine_get_history_count(void)
{
    return s_lua_history_count;
}

int lua_engine_get_history(uint32_t index, lua_engine_history_record_t *record)
{
    if ((record == NULL) || (index >= s_lua_history_count)) {
        return 0;
    }

    uint32_t oldest = s_lua_history_write_pos - s_lua_history_count;
    uint32_t pos = (oldest + index) % LUA_ENGINE_HISTORY_DEPTH;
    *record = s_lua_history[pos];
    return 1;
}

const char *lua_engine_status_text(lua_engine_status_t status)
{
    switch (status) {
    case LUA_ENGINE_STATUS_IDLE:
        return "IDLE";
    case LUA_ENGINE_STATUS_LOADING:
        return "LOADING";
    case LUA_ENGINE_STATUS_RUNNING:
        return "RUNNING";
    case LUA_ENGINE_STATUS_OK:
        return "OK";
    case LUA_ENGINE_STATUS_LOAD_ERROR:
        return "LOAD_ERROR";
    case LUA_ENGINE_STATUS_RUNTIME_ERROR:
        return "RUNTIME_ERROR";
    case LUA_ENGINE_STATUS_MEMORY_ERROR:
        return "MEMORY_ERROR";
    case LUA_ENGINE_STATUS_TIMEOUT:
        return "TIMEOUT";
    case LUA_ENGINE_STATUS_STOPPED:
        return "STOPPED";
    case LUA_ENGINE_STATUS_FS_ERROR:
        return "FS_ERROR";
    default:
        return "UNKNOWN";
    }
}

static lua_State *create_prepared_state(void)
{
    lua_State *L;

    g_lua_last_error[0] = '\0';
    g_lua_last_output[0] = '\0';
    s_hook_count = 0U;

    lua_heap_init();
    L = lua_newstate(lua_heap_alloc, NULL);
    if (L == NULL) {
        g_lua_status = LUA_ENGINE_STATUS_MEMORY_ERROR;
        copy_error("lua_newstate failed");
        lua_engine_refresh_heap_stats();
        return NULL;
    }

    open_safe_libs(L);
    lua_bindings_mcu_register(L);
    lua_bindings_awg_register(L);
    lua_bindings_osc_register(L);
    lua_bindings_lcr_register(L);
    lua_bindings_script_register(L);
    lua_sethook(L, lua_timeout_hook, LUA_MASKCOUNT, LUA_ENGINE_HOOK_INSTRUCTION_COUNT);

    return L;
}

static lua_engine_status_t run_loaded_chunk(lua_State *L)
{
    int status;

    lua_pushcfunction(L, lua_traceback);
    lua_insert(L, -2);
    status = lua_pcall(L, 0, 0, -2);
    if (status != LUA_OK) {
        if ((g_lua_status != LUA_ENGINE_STATUS_TIMEOUT) && (g_lua_status != LUA_ENGINE_STATUS_STOPPED)) {
            g_lua_status = LUA_ENGINE_STATUS_RUNTIME_ERROR;
        }
        copy_error(lua_tostring(L, -1));
        lua_close(L);
        lua_engine_refresh_heap_stats();
        return g_lua_status;
    }

    lua_close(L);
    g_lua_status = LUA_ENGINE_STATUS_OK;
    lua_engine_refresh_heap_stats();
    return g_lua_status;
}

lua_engine_status_t lua_engine_run_builtin_script(void)
{
    lua_State *L;
    int status;

    lua_engine_clear_stop_request();
    begin_run_timing(0U);
    copy_source_path("builtin");
    g_lua_status = LUA_ENGINE_STATUS_LOADING;

    L = create_prepared_state();
    if (L == NULL) {
        record_history(g_lua_status);
        return g_lua_status;
    }

    status = luaL_loadbufferx(L, s_builtin_script, sizeof(s_builtin_script) - 1U, "builtin", "t");
    if (status != LUA_OK) {
        g_lua_status = LUA_ENGINE_STATUS_LOAD_ERROR;
        copy_error(lua_tostring(L, -1));
        lua_close(L);
        lua_engine_refresh_heap_stats();
        record_history(g_lua_status);
        return g_lua_status;
    }

    g_lua_status = LUA_ENGINE_STATUS_RUNNING;
    (void)run_loaded_chunk(L);
    record_history(g_lua_status);
    return g_lua_status;
}

lua_engine_status_t lua_engine_run_file(const char *path)
{
    return lua_engine_run_file_ex(path, 0U);
}

lua_engine_status_t lua_engine_run_file_ex(const char *path, uint32_t timeout_ms)
{
    lua_State *L;
    lua_file_reader_t reader;
    int status;
    char chunk_name[112];
    FRESULT fres;

    if ((path == NULL) || (path[0] == '\0')) {
        path = LUA_ENGINE_DEFAULT_SCRIPT_PATH;
    }

    lua_engine_clear_stop_request();
    begin_run_timing(timeout_ms);
    copy_source_path(path);
    g_lua_status = LUA_ENGINE_STATUS_LOADING;

    fres = fs_sdnand_mount(1);
    if (fres != FR_OK) {
        g_lua_status = LUA_ENGINE_STATUS_FS_ERROR;
        copy_error("SD NAND mount failed");
        lua_engine_refresh_heap_stats();
        record_history(g_lua_status);
        return g_lua_status;
    }

    memset(&reader, 0, sizeof(reader));
    reader.result = f_open(&reader.file, path, FA_READ | FA_OPEN_EXISTING);
    if (reader.result != FR_OK) {
        g_lua_status = LUA_ENGINE_STATUS_FS_ERROR;
        copy_error("Lua script open failed");
        lua_engine_refresh_heap_stats();
        record_history(g_lua_status);
        return g_lua_status;
    }

    L = create_prepared_state();
    if (L == NULL) {
        (void)f_close(&reader.file);
        record_history(g_lua_status);
        return g_lua_status;
    }

    chunk_name[0] = '@';
    copy_string(&chunk_name[1], sizeof(chunk_name) - 1U, path);
    status = lua_load(L, lua_file_reader, &reader, chunk_name, "t");
    (void)f_close(&reader.file);

    if ((status != LUA_OK) || (reader.result != FR_OK)) {
        g_lua_status = (reader.result == FR_OK) ? LUA_ENGINE_STATUS_LOAD_ERROR : LUA_ENGINE_STATUS_FS_ERROR;
        copy_error((status != LUA_OK) ? lua_tostring(L, -1) : "Lua script read failed");
        lua_close(L);
        lua_engine_refresh_heap_stats();
        record_history(g_lua_status);
        return g_lua_status;
    }

    g_lua_status = LUA_ENGINE_STATUS_RUNNING;
    (void)run_loaded_chunk(L);
    record_history(g_lua_status);
    return g_lua_status;
}
