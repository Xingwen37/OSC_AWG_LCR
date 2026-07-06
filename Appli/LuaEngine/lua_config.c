#include "lua_config.h"

#include <stdio.h>
#include <string.h>

#include "fs_sdnand.h"
#include "lauxlib.h"
#include "lua.h"
#include "lua_heap.h"
#include "lua_script_paths.h"

#define LUA_CONFIG_MAX_FILE_SIZE         1024U
#define LUA_CONFIG_HOOK_INSTRUCTION_STEP 1000
#define LUA_CONFIG_MAX_HOOKS             64U

static uint32_t s_config_hook_count;

static void config_copy_string(char *dst, uint32_t dst_size, const char *src)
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

static void config_set_error(lua_config_t *config, lua_config_status_t status, const char *error)
{
    if (config == NULL) {
        return;
    }

    config->status = status;
    config_copy_string(config->error, sizeof(config->error), error);
}

static int is_allowed_log_level(const char *level)
{
    return (strcmp(level, "debug") == 0) ||
           (strcmp(level, "info") == 0) ||
           (strcmp(level, "warn") == 0) ||
           (strcmp(level, "error") == 0);
}

void lua_config_defaults(lua_config_t *config)
{
    if (config == NULL) {
        return;
    }

    memset(config, 0, sizeof(*config));
    config->autorun = true;
    config->timeout_ms = 0U;
    config_copy_string(config->default_script, sizeof(config->default_script), LUA_CONFIG_DEFAULT_SCRIPT_PATH);
    config_copy_string(config->log_level, sizeof(config->log_level), "info");
    config->status = LUA_CONFIG_STATUS_DEFAULTS;
}

int lua_config_normalize_script_path(const char *input, char *out, uint32_t out_size)
{
    return lua_script_path_normalize_file(input, out, out_size);
}

static void config_hook(lua_State *L, lua_Debug *ar)
{
    (void)ar;

    s_config_hook_count++;
    if (s_config_hook_count > LUA_CONFIG_MAX_HOOKS) {
        luaL_error(L, "Lua config instruction budget exceeded");
    }
}

static int validate_config_keys(lua_State *L, int table_index, lua_config_t *config)
{
    table_index = lua_absindex(L, table_index);
    lua_pushnil(L);
    while (lua_next(L, table_index) != 0) {
        const char *key = lua_tostring(L, -2);
        if ((key == NULL) ||
            ((strcmp(key, "autorun") != 0) &&
             (strcmp(key, "default_script") != 0) &&
             (strcmp(key, "timeout_ms") != 0) &&
             (strcmp(key, "log_level") != 0))) {
            config_set_error(config, LUA_CONFIG_STATUS_INVALID, "config has unsupported key");
            lua_pop(L, 1);
            return 0;
        }
        lua_pop(L, 1);
    }

    return 1;
}

static int read_config_table(lua_State *L, lua_config_t *config)
{
    int isnum = 0;
    lua_Integer timeout = 0;
    const char *text = NULL;
    char path[LUA_CONFIG_SCRIPT_PATH_SIZE];

    if (!lua_istable(L, -1)) {
        config_set_error(config, LUA_CONFIG_STATUS_INVALID, "config must return a table");
        return 0;
    }

    if (!validate_config_keys(L, -1, config)) {
        return 0;
    }

    lua_getfield(L, -1, "autorun");
    if (!lua_isnil(L, -1)) {
        if (!lua_isboolean(L, -1)) {
            config_set_error(config, LUA_CONFIG_STATUS_INVALID, "autorun must be boolean");
            lua_pop(L, 1);
            return 0;
        }
        config->autorun = lua_toboolean(L, -1) != 0;
    }
    lua_pop(L, 1);

    lua_getfield(L, -1, "default_script");
    if (!lua_isnil(L, -1)) {
        text = lua_tostring(L, -1);
        if ((text == NULL) || !lua_config_normalize_script_path(text, path, sizeof(path))) {
            config_set_error(config, LUA_CONFIG_STATUS_INVALID, "default_script is outside 1:/lua");
            lua_pop(L, 1);
            return 0;
        }
        config_copy_string(config->default_script, sizeof(config->default_script), path);
    }
    lua_pop(L, 1);

    lua_getfield(L, -1, "timeout_ms");
    if (!lua_isnil(L, -1)) {
        timeout = lua_tointegerx(L, -1, &isnum);
        if ((isnum == 0) || (timeout < 0) || (timeout > 600000)) {
            config_set_error(config, LUA_CONFIG_STATUS_INVALID, "timeout_ms must be 0..600000");
            lua_pop(L, 1);
            return 0;
        }
        config->timeout_ms = (uint32_t)timeout;
    }
    lua_pop(L, 1);

    lua_getfield(L, -1, "log_level");
    if (!lua_isnil(L, -1)) {
        text = lua_tostring(L, -1);
        if ((text == NULL) || !is_allowed_log_level(text)) {
            config_set_error(config, LUA_CONFIG_STATUS_INVALID, "log_level must be debug/info/warn/error");
            lua_pop(L, 1);
            return 0;
        }
        config_copy_string(config->log_level, sizeof(config->log_level), text);
    }
    lua_pop(L, 1);

    config_set_error(config, LUA_CONFIG_STATUS_LOADED, "");
    return 1;
}

lua_config_status_t lua_config_load(lua_config_t *config)
{
    FIL file;
    FRESULT res;
    FSIZE_t size;
    UINT bytes_read = 0U;
    char buffer[LUA_CONFIG_MAX_FILE_SIZE + 1U];
    lua_State *L;
    int status;

    lua_config_defaults(config);
    if (config == NULL) {
        return LUA_CONFIG_STATUS_INVALID;
    }

    res = fs_sdnand_mount(1);
    if (res != FR_OK) {
        config_set_error(config, LUA_CONFIG_STATUS_FS_ERROR, "SD NAND mount failed");
        return config->status;
    }

    res = f_open(&file, LUA_CONFIG_PATH, FA_READ | FA_OPEN_EXISTING);
    if ((res == FR_NO_FILE) || (res == FR_NO_PATH)) {
        config->status = LUA_CONFIG_STATUS_MISSING;
        config->error[0] = '\0';
        return config->status;
    }
    if (res != FR_OK) {
        config_set_error(config, LUA_CONFIG_STATUS_FS_ERROR, "config open failed");
        return config->status;
    }

    size = f_size(&file);
    if ((size == 0U) || (size > LUA_CONFIG_MAX_FILE_SIZE)) {
        (void)f_close(&file);
        config_set_error(config, LUA_CONFIG_STATUS_INVALID, "config size invalid");
        return config->status;
    }

    res = f_read(&file, buffer, (UINT)size, &bytes_read);
    (void)f_close(&file);
    if ((res != FR_OK) || (bytes_read != (UINT)size)) {
        config_set_error(config, LUA_CONFIG_STATUS_FS_ERROR, "config read failed");
        return config->status;
    }
    buffer[bytes_read] = '\0';

    lua_heap_init();
    L = lua_newstate(lua_heap_alloc, NULL);
    if (L == NULL) {
        config_set_error(config, LUA_CONFIG_STATUS_INVALID, "lua_newstate failed for config");
        return config->status;
    }

    s_config_hook_count = 0U;
    lua_sethook(L, config_hook, LUA_MASKCOUNT, LUA_CONFIG_HOOK_INSTRUCTION_STEP);
    status = luaL_loadbufferx(L, buffer, bytes_read, "@" LUA_CONFIG_PATH, "t");
    if (status == LUA_OK) {
        status = lua_pcall(L, 0, 1, 0);
    }

    if (status != LUA_OK) {
        config_set_error(config, LUA_CONFIG_STATUS_PARSE_ERROR, lua_tostring(L, -1));
        lua_close(L);
        return config->status;
    }

    (void)read_config_table(L, config);
    lua_close(L);
    return config->status;
}

FRESULT lua_config_save(const lua_config_t *config)
{
    FIL file;
    UINT bytes_written = 0U;
    FRESULT res;
    char script[256];
    const char *script_path;

    if (config == NULL) {
        return FR_INVALID_PARAMETER;
    }

    script_path = config->default_script;
    if (strncmp(script_path, lua_script_root_at(0), strlen(lua_script_root_at(0))) == 0 &&
        script_path[strlen(lua_script_root_at(0))] == '/') {
        script_path += strlen(lua_script_root_at(0)) + 1U;
    }

    res = fs_sdnand_mount(1);
    if (res != FR_OK) {
        return res;
    }

    res = f_mkdir(lua_script_root_at(0));
    if ((res != FR_OK) && (res != FR_EXIST)) {
        return res;
    }

    int len = snprintf(script,
                       sizeof(script),
                       "return {\r\n"
                       "  autorun = %s,\r\n"
                       "  default_script = \"%s\",\r\n"
                       "  timeout_ms = %lu,\r\n"
                       "  log_level = \"%s\",\r\n"
                       "}\r\n",
                       config->autorun ? "true" : "false",
                       script_path,
                       (unsigned long)config->timeout_ms,
                       config->log_level);
    if ((len <= 0) || ((size_t)len >= sizeof(script))) {
        return FR_INVALID_PARAMETER;
    }

    res = f_open(&file, LUA_CONFIG_PATH, FA_CREATE_ALWAYS | FA_WRITE);
    if (res != FR_OK) {
        return res;
    }

    res = f_write(&file, script, (UINT)len, &bytes_written);
    if ((res == FR_OK) && (bytes_written != (UINT)len)) {
        res = FR_DISK_ERR;
    }
    (void)f_close(&file);
    return res;
}

const char *lua_config_status_text(lua_config_status_t status)
{
    switch (status) {
    case LUA_CONFIG_STATUS_DEFAULTS:
        return "DEFAULTS";
    case LUA_CONFIG_STATUS_MISSING:
        return "MISSING";
    case LUA_CONFIG_STATUS_LOADED:
        return "LOADED";
    case LUA_CONFIG_STATUS_FS_ERROR:
        return "FS_ERROR";
    case LUA_CONFIG_STATUS_PARSE_ERROR:
        return "PARSE_ERROR";
    case LUA_CONFIG_STATUS_INVALID:
        return "INVALID";
    default:
        return "UNKNOWN";
    }
}
