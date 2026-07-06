#ifndef LUA_CONFIG_H
#define LUA_CONFIG_H

#include <stdbool.h>
#include <stdint.h>

#include "ff.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LUA_CONFIG_PATH                 "1:/lua/config.lua"
#define LUA_CONFIG_DEFAULT_SCRIPT_PATH  "1:/lua/main.lua"
#define LUA_CONFIG_SCRIPT_PATH_SIZE     96U
#define LUA_CONFIG_LOG_LEVEL_SIZE       16U
#define LUA_CONFIG_ERROR_SIZE           128U

typedef enum {
    LUA_CONFIG_STATUS_DEFAULTS = 0,
    LUA_CONFIG_STATUS_MISSING,
    LUA_CONFIG_STATUS_LOADED,
    LUA_CONFIG_STATUS_FS_ERROR,
    LUA_CONFIG_STATUS_PARSE_ERROR,
    LUA_CONFIG_STATUS_INVALID,
} lua_config_status_t;

typedef struct {
    bool autorun;
    uint32_t timeout_ms;
    char default_script[LUA_CONFIG_SCRIPT_PATH_SIZE];
    char log_level[LUA_CONFIG_LOG_LEVEL_SIZE];
    lua_config_status_t status;
    char error[LUA_CONFIG_ERROR_SIZE];
} lua_config_t;

void lua_config_defaults(lua_config_t *config);
lua_config_status_t lua_config_load(lua_config_t *config);
FRESULT lua_config_save(const lua_config_t *config);
int lua_config_normalize_script_path(const char *input, char *out, uint32_t out_size);
const char *lua_config_status_text(lua_config_status_t status);

#ifdef __cplusplus
}
#endif

#endif /* LUA_CONFIG_H */
