#ifndef LUA_SCRIPT_PATHS_H
#define LUA_SCRIPT_PATHS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LUA_SCRIPT_PATH_SIZE       128U
#define LUA_SCRIPT_UPLOAD_MAX_SIZE (32U * 1024U)

uint32_t lua_script_root_count(void);
const char *lua_script_root_at(uint32_t index);
int lua_script_path_normalize_file(const char *input, char *out, size_t out_size);
int lua_script_path_normalize_dir(const char *input, char *out, size_t out_size, int allow_empty);
int lua_script_path_is_allowed(const char *path);
int lua_script_path_is_lua_file(const char *path);

#ifdef __cplusplus
}
#endif

#endif /* LUA_SCRIPT_PATHS_H */
