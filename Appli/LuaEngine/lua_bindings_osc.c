#include "lua_bindings_osc.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "bridge/ui_backend_cmd.h"
#include "common/ui_osc_meta.h"
#include "data/osc_data.h"
#include "lauxlib.h"

static int lua_osc_push_error(lua_State *L, const char *message)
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

static int lua_osc_push_result(lua_State *L, ui_backend_result_t result, uint32_t seq)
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

static bool lua_osc_check_channel(lua_State *L, int index, ui_channel_t *channel)
{
    lua_Integer ch = luaL_checkinteger(L, index);
    if ((ch < 0) || (ch >= UI_CH_COUNT)) {
        return false;
    }

    *channel = (ui_channel_t)ch;
    return true;
}

static int lua_osc_submit(ui_backend_cmd_type_t type,
                          ui_channel_t channel,
                          float value_f32,
                          int32_t value_i32,
                          uint32_t value_u32,
                          lua_State *L)
{
    uint32_t seq = 0U;
    ui_backend_result_t result =
        ui_backend_cmd_submit_value_tracked(UI_BACKEND_DOMAIN_OSC,
                                            type,
                                            channel,
                                            0U,
                                            value_f32,
                                            value_i32,
                                            value_u32,
                                            &seq);
    return lua_osc_push_result(L, result, seq);
}

static int lua_osc_run(lua_State *L)
{
    int running = lua_toboolean(L, 1);
    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_RUNNING,
                          UI_CH_NONE,
                          0.0f,
                          running ? 1 : 0,
                          running ? 1U : 0U,
                          L);
}

static int lua_osc_single(lua_State *L)
{
    return lua_osc_submit(UI_BACKEND_CMD_OSC_SINGLE, UI_CH_NONE, 0.0f, 0, 0U, L);
}

static int lua_osc_set_time_scale(lua_State *L)
{
    lua_Number seconds = luaL_checknumber(L, 1);
    if (seconds <= 0.0) {
        return lua_osc_push_error(L, "OSC time scale must be positive");
    }

    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_TIME_SCALE,
                          UI_CH_NONE,
                          (float)seconds,
                          0,
                          0U,
                          L);
}

static int lua_osc_set_vscale(lua_State *L)
{
    ui_channel_t channel;
    lua_Number volts;

    if (!lua_osc_check_channel(L, 1, &channel)) {
        return lua_osc_push_error(L, "OSC channel must be 0 or 1");
    }

    volts = luaL_checknumber(L, 2);
    if (volts <= 0.0) {
        return lua_osc_push_error(L, "OSC volts/div must be positive");
    }

    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_VOLTAGE_SCALE,
                          channel,
                          (float)volts,
                          0,
                          0U,
                          L);
}

static int lua_osc_measure_index(const char *name)
{
    if (name == NULL) {
        return -1;
    }

    for (int i = 0; i < OSC_MEAS_BTN_COUNT; i++) {
        if (strcmp(name, OSC_MEAS_META[i].name) == 0) {
            return i;
        }
    }
    if (strcmp(name, "freq") == 0) return OSC_MEAS_BTN_FREQ;
    if (strcmp(name, "min") == 0) return OSC_MEAS_BTN_V_MIN;
    if (strcmp(name, "max") == 0) return OSC_MEAS_BTN_V_MAX;
    if (strcmp(name, "avg") == 0) return OSC_MEAS_BTN_V_AVG;
    if (strcmp(name, "vpp") == 0) return OSC_MEAS_BTN_V_PP;
    if (strcmp(name, "up_time") == 0) return OSC_MEAS_BTN_UP_TIME;
    if (strcmp(name, "down_time") == 0) return OSC_MEAS_BTN_DOWN_TIME;
    if (strcmp(name, "duty") == 0) return OSC_MEAS_BTN_DUTY;
    return -1;
}

static int lua_osc_measure(lua_State *L)
{
    ui_channel_t channel;
    const char *name;
    int index;

    if (!lua_osc_check_channel(L, 1, &channel)) {
        return lua_osc_push_error(L, "OSC channel must be 0 or 1");
    }

    name = luaL_checkstring(L, 2);
    index = lua_osc_measure_index(name);
    if (index < 0) {
        return lua_osc_push_error(L, "unknown OSC measurement");
    }

    lua_createtable(L, 0, 5);
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "ok");
    lua_pushinteger(L, (lua_Integer)channel);
    lua_setfield(L, -2, "ch");
    lua_pushstring(L, OSC_MEAS_META[index].name);
    lua_setfield(L, -2, "name");
    lua_pushinteger(L, (lua_Integer)OSC_MEAS_META[index].mask);
    lua_setfield(L, -2, "mask");
    lua_pushnumber(L, (lua_Number)osc_data_get_meas_value(channel, index));
    lua_setfield(L, -2, "value");
    return 1;
}

void lua_bindings_osc_register(lua_State *L)
{
    static const luaL_Reg osc_funcs[] = {
        {"run", lua_osc_run},
        {"single", lua_osc_single},
        {"set_time_scale", lua_osc_set_time_scale},
        {"set_vscale", lua_osc_set_vscale},
        {"measure", lua_osc_measure},
        {NULL, NULL},
    };

    luaL_newlib(L, osc_funcs);
    lua_setglobal(L, "osc");
}
