#include "lua_bindings_script.h"

#include <stdint.h>
#include <string.h>

#include "ff.h"
#include "fs_sdnand.h"
#include "lauxlib.h"
#include "lua_script_paths.h"
#include "lua_service.h"

static int lua_script_push_error(lua_State *L, const char *message)
{
    lua_createtable(L, 0, 2);
    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "ok");
    lua_pushstring(L, message);
    lua_setfield(L, -2, "error");
    return 1;
}

static int lua_script_roots(lua_State *L)
{
    lua_createtable(L, (int)lua_script_root_count(), 0);
    for (uint32_t i = 0U; i < lua_script_root_count(); i++) {
        lua_pushstring(L, lua_script_root_at(i));
        lua_rawseti(L, -2, (lua_Integer)i + 1);
    }
    return 1;
}

static int lua_script_list(lua_State *L)
{
    const char *input = luaL_optstring(L, 1, "");
    char path[LUA_SCRIPT_PATH_SIZE];
    DIR dir;
    FILINFO info;
    FRESULT res;
    int index = 1;

    if (!lua_script_path_normalize_dir(input, path, sizeof(path), 1)) {
        return lua_script_push_error(L, "invalid script path");
    }

    res = fs_sdnand_mount(1);
    if (res != FR_OK) {
        return lua_script_push_error(L, "SD NAND mount failed");
    }

    res = f_opendir(&dir, path);
    if (res != FR_OK) {
        return lua_script_push_error(L, "script directory open failed");
    }

    lua_createtable(L, 0, 3);
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "ok");
    lua_pushstring(L, path);
    lua_setfield(L, -2, "path");
    lua_newtable(L);
    while (f_readdir(&dir, &info) == FR_OK && info.fname[0] != '\0') {
        if (((info.fattrib & AM_DIR) == 0U) && lua_script_path_is_lua_file(info.fname)) {
            lua_pushstring(L, info.fname);
            lua_rawseti(L, -2, index++);
        }
    }
    lua_setfield(L, -2, "files");
    (void)f_closedir(&dir);
    return 1;
}

static int lua_script_set_default(lua_State *L)
{
    const char *input = luaL_checkstring(L, 1);
    char path[LUA_SCRIPT_PATH_SIZE];
    FRESULT res;

    if (!lua_script_path_normalize_file(input, path, sizeof(path))) {
        return lua_script_push_error(L, "invalid script path");
    }

    res = lua_service_set_default_script(path);
    if (res != FR_OK) {
        return lua_script_push_error(L, "default script save failed");
    }

    lua_createtable(L, 0, 2);
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "ok");
    lua_pushstring(L, path);
    lua_setfield(L, -2, "path");
    return 1;
}

static int lua_script_run_next(lua_State *L)
{
    const char *input = luaL_checkstring(L, 1);
    uint32_t timeout_ms = (uint32_t)luaL_optinteger(L, 2, 0);
    char path[LUA_SCRIPT_PATH_SIZE];
    UINT status;

    if (!lua_script_path_normalize_file(input, path, sizeof(path))) {
        return lua_script_push_error(L, "invalid script path");
    }

    status = lua_service_request_run_next(path, timeout_ms);
    if (status != TX_SUCCESS) {
        return lua_script_push_error(L, "run_next request failed");
    }

    lua_createtable(L, 0, 3);
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "ok");
    lua_pushstring(L, path);
    lua_setfield(L, -2, "path");
    lua_pushinteger(L, (lua_Integer)timeout_ms);
    lua_setfield(L, -2, "timeout_ms");
    return 1;
}

void lua_bindings_script_register(lua_State *L)
{
    static const luaL_Reg script_funcs[] = {
        {"roots", lua_script_roots},
        {"list", lua_script_list},
        {"set_default", lua_script_set_default},
        {"run_next", lua_script_run_next},
        {NULL, NULL},
    };

    luaL_newlib(L, script_funcs);
    lua_setglobal(L, "script");
}
