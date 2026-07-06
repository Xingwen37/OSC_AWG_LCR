#include "lua_bindings_awg.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "bridge/ui_backend_cmd.h"
#include "common/ui_awg_meta.h"
#include "lauxlib.h"

static int lua_awg_push_result(lua_State *L, ui_backend_result_t result, uint32_t seq)
{
    lua_createtable(L, 0, 3);
    lua_pushboolean(L, result == UI_BACKEND_OK);
    lua_setfield(L, -2, "ok");
    lua_pushinteger(L, (lua_Integer)seq);
    lua_setfield(L, -2, "seq");
    lua_pushinteger(L, (lua_Integer)result);
    lua_setfield(L, -2, "result");
    return 1;
}

static int lua_awg_push_error(lua_State *L, const char *message)
{
    lua_createtable(L, 0, 3);
    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "ok");
    lua_pushinteger(L, 0);
    lua_setfield(L, -2, "seq");
    lua_pushstring(L, message);
    lua_setfield(L, -2, "error");
    return 1;
}

static bool lua_awg_check_channel(lua_State *L, int index, ui_channel_t *channel)
{
    lua_Integer ch = luaL_checkinteger(L, index);
    if ((ch < 0) || (ch >= UI_CH_COUNT)) {
        return false;
    }

    *channel = (ui_channel_t)ch;
    return true;
}

static int lua_awg_submit_param(lua_State *L, awg_param_t param)
{
    ui_channel_t channel;
    uint32_t seq = 0U;

    if (!lua_awg_check_channel(L, 1, &channel)) {
        return lua_awg_push_error(L, "AWG channel must be 0 or 1");
    }

    lua_Number value = luaL_checknumber(L, 2);
    ui_backend_result_t result =
        ui_backend_cmd_submit_value_tracked(UI_BACKEND_DOMAIN_AWG,
                                            UI_BACKEND_CMD_AWG_SET_PARAM,
                                            channel,
                                            (uint16_t)param,
                                            (float)value,
                                            0,
                                            0U,
                                            &seq);
    return lua_awg_push_result(L, result, seq);
}

static awg_wave_type_t lua_awg_parse_wave(lua_State *L, int index, bool *ok)
{
    *ok = true;

    if (lua_isinteger(L, index)) {
        lua_Integer wave = lua_tointeger(L, index);
        if ((wave >= 0) && (wave < AWG_WAVE_COUNT)) {
            return (awg_wave_type_t)wave;
        }
        *ok = false;
        return AWG_WAVE_NONE;
    }

    const char *name = luaL_checkstring(L, index);
    if (strcmp(name, "sine") == 0) {
        return AWG_WAVE_SINE;
    }
    if (strcmp(name, "square") == 0) {
        return AWG_WAVE_SQUARE;
    }
    if (strcmp(name, "triangle") == 0) {
        return AWG_WAVE_TRIANGLE;
    }
    if (strcmp(name, "pulse") == 0) {
        return AWG_WAVE_PULSE;
    }
    if (strcmp(name, "noise") == 0) {
        return AWG_WAVE_NOISE;
    }

    *ok = false;
    return AWG_WAVE_NONE;
}

static int lua_awg_set_freq(lua_State *L)
{
    return lua_awg_submit_param(L, AWG_PARAM_FREQ);
}

static int lua_awg_set_vpp(lua_State *L)
{
    return lua_awg_submit_param(L, AWG_PARAM_VPP);
}

static int lua_awg_set_offset(lua_State *L)
{
    return lua_awg_submit_param(L, AWG_PARAM_OFFSET);
}

static int lua_awg_set_wave(lua_State *L)
{
    ui_channel_t channel;
    uint32_t seq = 0U;
    bool ok;

    if (!lua_awg_check_channel(L, 1, &channel)) {
        return lua_awg_push_error(L, "AWG channel must be 0 or 1");
    }

    awg_wave_type_t wave = lua_awg_parse_wave(L, 2, &ok);
    if (!ok) {
        return lua_awg_push_error(L, "AWG wave must be sine/square/triangle/pulse/noise or 0..4");
    }

    ui_backend_result_t result =
        ui_backend_cmd_submit_value_tracked(UI_BACKEND_DOMAIN_AWG,
                                            UI_BACKEND_CMD_AWG_SET_WAVE_TYPE,
                                            channel,
                                            0U,
                                            0.0f,
                                            (int32_t)wave,
                                            (uint32_t)wave,
                                            &seq);
    return lua_awg_push_result(L, result, seq);
}

static int lua_awg_output(lua_State *L)
{
    ui_channel_t channel;
    uint32_t seq = 0U;

    if (!lua_awg_check_channel(L, 1, &channel)) {
        return lua_awg_push_error(L, "AWG channel must be 0 or 1");
    }

    int enabled = lua_toboolean(L, 2);
    ui_backend_result_t result =
        ui_backend_cmd_submit_value_tracked(UI_BACKEND_DOMAIN_AWG,
                                            UI_BACKEND_CMD_AWG_SET_CHANNEL_ENABLED,
                                            channel,
                                            0U,
                                            0.0f,
                                            enabled ? 1 : 0,
                                            enabled ? 1U : 0U,
                                            &seq);
    return lua_awg_push_result(L, result, seq);
}

void lua_bindings_awg_register(lua_State *L)
{
    static const luaL_Reg awg_funcs[] = {
        {"set_freq", lua_awg_set_freq},
        {"set_vpp", lua_awg_set_vpp},
        {"set_offset", lua_awg_set_offset},
        {"set_wave", lua_awg_set_wave},
        {"output", lua_awg_output},
        {NULL, NULL},
    };

    luaL_newlib(L, awg_funcs);
    lua_setglobal(L, "awg");
}
