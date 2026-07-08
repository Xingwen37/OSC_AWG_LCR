#include "lua_bindings_awg.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "bridge/ui_backend_cmd.h"
#include "common/ui_awg_meta.h"
#include "lauxlib.h"
#include "lua_bindings_common.h"

static bool lua_awg_parse_wave(lua_State *L, int index, awg_wave_type_t *wave)
{
    if (lua_isinteger(L, index)) {
        lua_Integer value = lua_tointeger(L, index);
        if ((value >= 0) && (value < AWG_WAVE_COUNT)) {
            *wave = (awg_wave_type_t)value;
            return true;
        }
        return false;
    }

    const char *name = luaL_checkstring(L, index);
    if (strcmp(name, "sine") == 0) {
        *wave = AWG_WAVE_SINE;
    } else if (strcmp(name, "square") == 0) {
        *wave = AWG_WAVE_SQUARE;
    } else if (strcmp(name, "triangle") == 0) {
        *wave = AWG_WAVE_TRIANGLE;
    } else if (strcmp(name, "pulse") == 0) {
        *wave = AWG_WAVE_PULSE;
    } else if (strcmp(name, "noise") == 0) {
        *wave = AWG_WAVE_NOISE;
    } else {
        return false;
    }
    return true;
}

static int lua_awg_submit_param(lua_State *L, awg_param_t param)
{
    ui_channel_t channel;

    if (!lua_bindings_check_channel(L, 1, &channel)) {
        return lua_bindings_push_error(L, "AWG channel must be 1/2, ch1, or ch2");
    }

    lua_Number value = luaL_checknumber(L, 2);
    return lua_bindings_submit_and_push(L,
                                        UI_BACKEND_DOMAIN_AWG,
                                        UI_BACKEND_CMD_AWG_SET_PARAM,
                                        channel,
                                        (uint16_t)param,
                                        (float)value,
                                        0,
                                        0U);
}

static ui_backend_result_t lua_awg_submit_param_value(ui_channel_t channel,
                                                      awg_param_t param,
                                                      float value,
                                                      uint32_t *seq)
{
    return lua_bindings_submit(UI_BACKEND_DOMAIN_AWG,
                               UI_BACKEND_CMD_AWG_SET_PARAM,
                               channel,
                               (uint16_t)param,
                               value,
                               0,
                               0U,
                               seq);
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
    awg_wave_type_t wave;

    if (!lua_bindings_check_channel(L, 1, &channel)) {
        return lua_bindings_push_error(L, "AWG channel must be 1/2, ch1, or ch2");
    }
    if (!lua_awg_parse_wave(L, 2, &wave)) {
        return lua_bindings_push_error(L, "AWG wave must be sine/square/triangle/pulse/noise or 0..4");
    }

    return lua_bindings_submit_and_push(L,
                                        UI_BACKEND_DOMAIN_AWG,
                                        UI_BACKEND_CMD_AWG_SET_WAVE_TYPE,
                                        channel,
                                        0U,
                                        0.0f,
                                        (int32_t)wave,
                                        (uint32_t)wave);
}

static int lua_awg_output(lua_State *L)
{
    ui_channel_t channel;
    int enabled;

    if (!lua_bindings_check_channel(L, 1, &channel)) {
        return lua_bindings_push_error(L, "AWG channel must be 1/2, ch1, or ch2");
    }

    enabled = lua_toboolean(L, 2);
    return lua_bindings_submit_and_push(L,
                                        UI_BACKEND_DOMAIN_AWG,
                                        UI_BACKEND_CMD_AWG_SET_CHANNEL_ENABLED,
                                        channel,
                                        0U,
                                        0.0f,
                                        enabled ? 1 : 0,
                                        enabled ? 1U : 0U);
}

static int lua_awg_configure(lua_State *L)
{
    ui_channel_t channel;
    int out_index = 1;
    int batch;

    if (!lua_bindings_check_channel(L, 1, &channel)) {
        return lua_bindings_push_error(L, "AWG channel must be 1/2, ch1, or ch2");
    }
    luaL_checktype(L, 2, LUA_TTABLE);

    batch = lua_bindings_batch_begin(L);

    lua_getfield(L, 2, "freq");
    if (!lua_isnil(L, -1)) {
        uint32_t seq = 0U;
        ui_backend_result_t result = lua_awg_submit_param_value(channel, AWG_PARAM_FREQ,
                                                                (float)luaL_checknumber(L, -1),
                                                                &seq);
        lua_bindings_batch_add_result(L, batch, &out_index, "freq", result, seq);
    }
    lua_pop(L, 1);

    lua_getfield(L, 2, "vpp");
    if (!lua_isnil(L, -1)) {
        uint32_t seq = 0U;
        ui_backend_result_t result = lua_awg_submit_param_value(channel, AWG_PARAM_VPP,
                                                                (float)luaL_checknumber(L, -1),
                                                                &seq);
        lua_bindings_batch_add_result(L, batch, &out_index, "vpp", result, seq);
    }
    lua_pop(L, 1);

    lua_getfield(L, 2, "offset");
    if (!lua_isnil(L, -1)) {
        uint32_t seq = 0U;
        ui_backend_result_t result = lua_awg_submit_param_value(channel, AWG_PARAM_OFFSET,
                                                                (float)luaL_checknumber(L, -1),
                                                                &seq);
        lua_bindings_batch_add_result(L, batch, &out_index, "offset", result, seq);
    }
    lua_pop(L, 1);

    lua_getfield(L, 2, "wave");
    if (!lua_isnil(L, -1)) {
        uint32_t seq = 0U;
        awg_wave_type_t wave;
        ui_backend_result_t result;
        if (!lua_awg_parse_wave(L, -1, &wave)) {
            lua_pop(L, 1);
            return lua_bindings_push_error(L, "AWG wave must be sine/square/triangle/pulse/noise or 0..4");
        }
        result = lua_bindings_submit(UI_BACKEND_DOMAIN_AWG,
                                     UI_BACKEND_CMD_AWG_SET_WAVE_TYPE,
                                     channel,
                                     0U,
                                     0.0f,
                                     (int32_t)wave,
                                     (uint32_t)wave,
                                     &seq);
        lua_bindings_batch_add_result(L, batch, &out_index, "wave", result, seq);
    }
    lua_pop(L, 1);

    lua_getfield(L, 2, "output");
    if (!lua_isnil(L, -1)) {
        uint32_t seq = 0U;
        int enabled = lua_toboolean(L, -1);
        ui_backend_result_t result =
            lua_bindings_submit(UI_BACKEND_DOMAIN_AWG,
                                UI_BACKEND_CMD_AWG_SET_CHANNEL_ENABLED,
                                channel,
                                0U,
                                0.0f,
                                enabled ? 1 : 0,
                                enabled ? 1U : 0U,
                                &seq);
        lua_bindings_batch_add_result(L, batch, &out_index, "output", result, seq);
    }
    lua_pop(L, 1);

    return 1;
}

static int lua_awg_status(lua_State *L)
{
    return lua_bindings_status(L, "AWG");
}

static int lua_awg_wait(lua_State *L)
{
    return lua_bindings_wait(L, "AWG");
}

void lua_bindings_awg_register(lua_State *L)
{
    static const luaL_Reg awg_funcs[] = {
        {"set_freq", lua_awg_set_freq},
        {"set_vpp", lua_awg_set_vpp},
        {"set_offset", lua_awg_set_offset},
        {"set_wave", lua_awg_set_wave},
        {"output", lua_awg_output},
        {"configure", lua_awg_configure},
        {"status", lua_awg_status},
        {"wait", lua_awg_wait},
        {NULL, NULL},
    };

    luaL_newlib(L, awg_funcs);
    lua_setglobal(L, "awg");
}
