#include "lua_bindings_osc.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "bridge/ui_backend_cmd.h"
#include "common/ui_osc_meta.h"
#include "data/osc_data.h"
#include "lauxlib.h"
#include "lua_bindings_common.h"

static const lua_enum_entry_t OSC_COUPLING_ENUM[] = {
    {"dc", OSC_COUPLING_DC},
    {"ac", OSC_COUPLING_AC},
    {"gnd", OSC_COUPLING_GND},
    {NULL, 0},
};

static const lua_enum_entry_t OSC_ACQUIRE_ENUM[] = {
    {"normal", OSC_ACQUIRE_NORMAL},
    {"peak", OSC_ACQUIRE_PEAK},
    {"average", OSC_ACQUIRE_AVERAGE},
    {NULL, 0},
};

static const lua_enum_entry_t OSC_TRIGGER_MODE_ENUM[] = {
    {"auto", OSC_TRIGGER_MODE_AUTO},
    {"normal", OSC_TRIGGER_MODE_NORMAL},
    {"single", OSC_TRIGGER_MODE_SINGLE},
    {NULL, 0},
};

static const lua_enum_entry_t OSC_TRIGGER_SLOPE_ENUM[] = {
    {"rising", OSC_TRIGGER_SLOPE_RISING},
    {"falling", OSC_TRIGGER_SLOPE_FALLING},
    {NULL, 0},
};

static int lua_osc_submit(ui_backend_cmd_type_t type,
                          ui_channel_t channel,
                          uint16_t param_id,
                          float value_f32,
                          int32_t value_i32,
                          uint32_t value_u32,
                          lua_State *L)
{
    return lua_bindings_submit_and_push(L,
                                        UI_BACKEND_DOMAIN_OSC,
                                        type,
                                        channel,
                                        param_id,
                                        value_f32,
                                        value_i32,
                                        value_u32);
}

static ui_backend_result_t lua_osc_submit_raw(ui_backend_cmd_type_t type,
                                              ui_channel_t channel,
                                              uint16_t param_id,
                                              float value_f32,
                                              int32_t value_i32,
                                              uint32_t value_u32,
                                              uint32_t *seq)
{
    return lua_bindings_submit(UI_BACKEND_DOMAIN_OSC,
                               type,
                               channel,
                               param_id,
                               value_f32,
                               value_i32,
                               value_u32,
                               seq);
}

static int lua_osc_run(lua_State *L)
{
    int running = lua_toboolean(L, 1);
    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_RUNNING,
                          UI_CH_NONE,
                          0U,
                          0.0f,
                          running ? 1 : 0,
                          running ? 1U : 0U,
                          L);
}

static int lua_osc_stop(lua_State *L)
{
    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_RUNNING,
                          UI_CH_NONE,
                          0U,
                          0.0f,
                          0,
                          0U,
                          L);
}

static int lua_osc_single(lua_State *L)
{
    return lua_osc_submit(UI_BACKEND_CMD_OSC_SINGLE, UI_CH_NONE, 0U, 0.0f, 0, 0U, L);
}

static int lua_osc_auto(lua_State *L)
{
    ui_channel_t channel;
    if (!lua_bindings_opt_channel(L, 1, UI_CH_1, &channel)) {
        return lua_bindings_push_error(L, "OSC channel must be 1/2, ch1, or ch2");
    }
    return lua_osc_submit(UI_BACKEND_CMD_OSC_AUTO,
                          channel,
                          0U,
                          0.0f,
                          (int32_t)OSC_TRIGGER_MODE_AUTO,
                          (uint32_t)OSC_TRIGGER_MODE_AUTO,
                          L);
}

static int lua_osc_clear(lua_State *L)
{
    return lua_osc_submit(UI_BACKEND_CMD_OSC_CLEAR, UI_CH_NONE, 0U, 0.0f, 0, 0U, L);
}

static int lua_osc_default(lua_State *L)
{
    return lua_osc_submit(UI_BACKEND_CMD_OSC_DEFAULT, UI_CH_NONE, 0U, 0.0f, 0, 0U, L);
}

static int lua_osc_set_time_scale(lua_State *L)
{
    lua_Number seconds = luaL_checknumber(L, 1);
    if (seconds <= 0.0) {
        return lua_bindings_push_error(L, "OSC time scale must be positive");
    }

    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_TIME_SCALE,
                          UI_CH_NONE,
                          0U,
                          (float)seconds,
                          0,
                          0U,
                          L);
}

static int lua_osc_set_time_offset(lua_State *L)
{
    lua_Number seconds = luaL_checknumber(L, 1);
    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_TIME_OFFSET,
                          UI_CH_NONE,
                          0U,
                          (float)seconds,
                          0,
                          0U,
                          L);
}

static int lua_osc_set_vscale(lua_State *L)
{
    ui_channel_t channel;
    lua_Number volts;

    if (!lua_bindings_check_channel(L, 1, &channel)) {
        return lua_bindings_push_error(L, "OSC channel must be 1/2, ch1, or ch2");
    }

    volts = luaL_checknumber(L, 2);
    if (volts <= 0.0) {
        return lua_bindings_push_error(L, "OSC volts/div must be positive");
    }

    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_VOLTAGE_SCALE,
                          channel,
                          0U,
                          (float)volts,
                          0,
                          0U,
                          L);
}

static int lua_osc_set_voffset(lua_State *L)
{
    ui_channel_t channel;

    if (!lua_bindings_check_channel(L, 1, &channel)) {
        return lua_bindings_push_error(L, "OSC channel must be 1/2, ch1, or ch2");
    }

    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_VOLTAGE_OFFSET,
                          channel,
                          0U,
                          (float)luaL_checknumber(L, 2),
                          0,
                          0U,
                          L);
}

static int lua_osc_channel(lua_State *L)
{
    ui_channel_t channel;
    int enabled;

    if (!lua_bindings_check_channel(L, 1, &channel)) {
        return lua_bindings_push_error(L, "OSC channel must be 1/2, ch1, or ch2");
    }

    enabled = lua_toboolean(L, 2);
    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_CHANNEL_ENABLED,
                          channel,
                          0U,
                          0.0f,
                          enabled ? 1 : 0,
                          enabled ? 1U : 0U,
                          L);
}

static int lua_osc_waveform(lua_State *L)
{
    ui_channel_t channel;
    int enabled;

    if (!lua_bindings_check_channel(L, 1, &channel)) {
        return lua_bindings_push_error(L, "OSC channel must be 1/2, ch1, or ch2");
    }

    enabled = lua_toboolean(L, 2);
    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_WAVEFORM_ENABLED,
                          channel,
                          0U,
                          0.0f,
                          enabled ? 1 : 0,
                          enabled ? 1U : 0U,
                          L);
}

static int lua_osc_set_coupling(lua_State *L)
{
    ui_channel_t channel;
    int32_t coupling;

    if (!lua_bindings_check_channel(L, 1, &channel)) {
        return lua_bindings_push_error(L, "OSC channel must be 1/2, ch1, or ch2");
    }
    if (!lua_bindings_parse_enum(L, 2, OSC_COUPLING_ENUM, &coupling) ||
        (coupling < 0) || (coupling >= OSC_COUPLING_COUNT)) {
        return lua_bindings_push_error(L, "OSC coupling must be dc/ac/gnd");
    }

    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_COUPLING,
                          channel,
                          0U,
                          0.0f,
                          coupling,
                          (uint32_t)coupling,
                          L);
}

static int lua_osc_set_probe(lua_State *L)
{
    ui_channel_t channel;
    lua_Integer probe;

    if (!lua_bindings_check_channel(L, 1, &channel)) {
        return lua_bindings_push_error(L, "OSC channel must be 1/2, ch1, or ch2");
    }

    probe = luaL_checkinteger(L, 2);
    if ((probe != 1) && (probe != 10)) {
        return lua_bindings_push_error(L, "OSC probe must be 1 or 10");
    }

    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_INPUT_RANGE,
                          channel,
                          0U,
                          0.0f,
                          (int32_t)probe,
                          (uint32_t)probe,
                          L);
}

static int lua_osc_set_acquire_mode(lua_State *L)
{
    int32_t mode;
    if (!lua_bindings_parse_enum(L, 1, OSC_ACQUIRE_ENUM, &mode) ||
        (mode < 0) || (mode >= OSC_ACQUIRE_COUNT)) {
        return lua_bindings_push_error(L, "OSC acquire mode must be normal/peak/average");
    }

    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_ACQUIRE_MODE,
                          UI_CH_NONE,
                          0U,
                          0.0f,
                          mode,
                          (uint32_t)mode,
                          L);
}

static int lua_osc_set_trigger_mode(lua_State *L)
{
    int32_t mode;
    if (!lua_bindings_parse_enum(L, 1, OSC_TRIGGER_MODE_ENUM, &mode) ||
        (mode < 0) || (mode >= OSC_TRIGGER_MODE_COUNT)) {
        return lua_bindings_push_error(L, "OSC trigger mode must be auto/normal/single");
    }

    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_TRIGGER_MODE,
                          UI_CH_NONE,
                          0U,
                          0.0f,
                          mode,
                          (uint32_t)mode,
                          L);
}

static int lua_osc_set_trigger_source(lua_State *L)
{
    ui_channel_t channel;
    if (!lua_bindings_check_channel(L, 1, &channel)) {
        return lua_bindings_push_error(L, "OSC trigger source must be 1/2, ch1, or ch2");
    }

    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_TRIGGER_SOURCE,
                          UI_CH_NONE,
                          0U,
                          0.0f,
                          (int32_t)channel,
                          (uint32_t)channel,
                          L);
}

static int lua_osc_set_trigger_slope(lua_State *L)
{
    int32_t slope;
    if (!lua_bindings_parse_enum(L, 1, OSC_TRIGGER_SLOPE_ENUM, &slope) ||
        (slope < 0) || (slope >= OSC_TRIGGER_SLOPE_COUNT)) {
        return lua_bindings_push_error(L, "OSC trigger slope must be rising/falling");
    }

    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_TRIGGER_SLOPE,
                          UI_CH_NONE,
                          0U,
                          0.0f,
                          slope,
                          (uint32_t)slope,
                          L);
}

static int lua_osc_set_trigger_level(lua_State *L)
{
    ui_channel_t channel;
    if (!lua_bindings_check_channel(L, 1, &channel)) {
        return lua_bindings_push_error(L, "OSC channel must be 1/2, ch1, or ch2");
    }

    return lua_osc_submit(UI_BACKEND_CMD_OSC_SET_TRIGGER_LEVEL,
                          channel,
                          0U,
                          (float)luaL_checknumber(L, 2),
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

    if (!lua_bindings_check_channel(L, 1, &channel)) {
        return lua_bindings_push_error(L, "OSC channel must be 1/2, ch1, or ch2");
    }

    name = luaL_checkstring(L, 2);
    index = lua_osc_measure_index(name);
    if (index < 0) {
        return lua_bindings_push_error(L, "unknown OSC measurement");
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

static void lua_osc_add_config_float(lua_State *L, int batch, int table_index,
                                     int *out_index,
                                     const char *field, ui_backend_cmd_type_t type,
                                     ui_channel_t channel)
{
    lua_getfield(L, table_index, field);
    if (!lua_isnil(L, -1)) {
        uint32_t seq = 0U;
        ui_backend_result_t result =
            lua_osc_submit_raw(type, channel, 0U, (float)luaL_checknumber(L, -1), 0, 0U, &seq);
        lua_bindings_batch_add_result(L, batch, out_index, field, result, seq);
    }
    lua_pop(L, 1);
}

static void lua_osc_add_config_bool(lua_State *L, int batch, int table_index,
                                    int *out_index,
                                    const char *field, ui_backend_cmd_type_t type,
                                    ui_channel_t channel)
{
    lua_getfield(L, table_index, field);
    if (!lua_isnil(L, -1)) {
        int enabled = lua_toboolean(L, -1);
        uint32_t seq = 0U;
        ui_backend_result_t result =
            lua_osc_submit_raw(type, channel, 0U, 0.0f, enabled ? 1 : 0,
                               enabled ? 1U : 0U, &seq);
        lua_bindings_batch_add_result(L, batch, out_index, field, result, seq);
    }
    lua_pop(L, 1);
}

static int lua_osc_configure(lua_State *L)
{
    int out_index = 1;
    int batch;

    luaL_checktype(L, 1, LUA_TTABLE);
    batch = lua_bindings_batch_begin(L);

    lua_osc_add_config_float(L, batch, 1, &out_index, "time_scale",
                             UI_BACKEND_CMD_OSC_SET_TIME_SCALE, UI_CH_NONE);
    lua_osc_add_config_float(L, batch, 1, &out_index, "time_offset",
                             UI_BACKEND_CMD_OSC_SET_TIME_OFFSET, UI_CH_NONE);

    lua_getfield(L, 1, "acquire_mode");
    if (!lua_isnil(L, -1)) {
        int32_t mode;
        if (!lua_bindings_parse_enum(L, -1, OSC_ACQUIRE_ENUM, &mode) ||
            (mode < 0) || (mode >= OSC_ACQUIRE_COUNT)) {
            lua_pop(L, 1);
            return lua_bindings_push_error(L, "OSC acquire mode must be normal/peak/average");
        }
        uint32_t seq = 0U;
        ui_backend_result_t result =
            lua_osc_submit_raw(UI_BACKEND_CMD_OSC_SET_ACQUIRE_MODE, UI_CH_NONE, 0U,
                               0.0f, mode, (uint32_t)mode, &seq);
        lua_bindings_batch_add_result(L, batch, &out_index, "acquire_mode", result, seq);
    }
    lua_pop(L, 1);

    lua_getfield(L, 1, "trigger_mode");
    if (!lua_isnil(L, -1)) {
        int32_t mode;
        if (!lua_bindings_parse_enum(L, -1, OSC_TRIGGER_MODE_ENUM, &mode) ||
            (mode < 0) || (mode >= OSC_TRIGGER_MODE_COUNT)) {
            lua_pop(L, 1);
            return lua_bindings_push_error(L, "OSC trigger mode must be auto/normal/single");
        }
        uint32_t seq = 0U;
        ui_backend_result_t result =
            lua_osc_submit_raw(UI_BACKEND_CMD_OSC_SET_TRIGGER_MODE, UI_CH_NONE, 0U,
                               0.0f, mode, (uint32_t)mode, &seq);
        lua_bindings_batch_add_result(L, batch, &out_index, "trigger_mode", result, seq);
    }
    lua_pop(L, 1);

    lua_getfield(L, 1, "trigger_source");
    if (!lua_isnil(L, -1)) {
        ui_channel_t channel;
        if (!lua_bindings_check_channel(L, -1, &channel)) {
            lua_pop(L, 1);
            return lua_bindings_push_error(L, "OSC trigger source must be 1/2, ch1, or ch2");
        }
        uint32_t seq = 0U;
        ui_backend_result_t result =
            lua_osc_submit_raw(UI_BACKEND_CMD_OSC_SET_TRIGGER_SOURCE, UI_CH_NONE, 0U,
                               0.0f, (int32_t)channel, (uint32_t)channel, &seq);
        lua_bindings_batch_add_result(L, batch, &out_index, "trigger_source", result, seq);
    }
    lua_pop(L, 1);

    lua_getfield(L, 1, "trigger_slope");
    if (!lua_isnil(L, -1)) {
        int32_t slope;
        if (!lua_bindings_parse_enum(L, -1, OSC_TRIGGER_SLOPE_ENUM, &slope) ||
            (slope < 0) || (slope >= OSC_TRIGGER_SLOPE_COUNT)) {
            lua_pop(L, 1);
            return lua_bindings_push_error(L, "OSC trigger slope must be rising/falling");
        }
        uint32_t seq = 0U;
        ui_backend_result_t result =
            lua_osc_submit_raw(UI_BACKEND_CMD_OSC_SET_TRIGGER_SLOPE, UI_CH_NONE, 0U,
                               0.0f, slope, (uint32_t)slope, &seq);
        lua_bindings_batch_add_result(L, batch, &out_index, "trigger_slope", result, seq);
    }
    lua_pop(L, 1);

    for (int ch = 0; ch < UI_CH_COUNT; ch++) {
        const char *field = ch == 0 ? "ch1" : "ch2";
        lua_getfield(L, 1, field);
        if (lua_istable(L, -1)) {
            int ch_table = lua_gettop(L);
            ui_channel_t channel = (ui_channel_t)ch;
            lua_osc_add_config_float(L, batch, ch_table, &out_index, "vscale",
                                     UI_BACKEND_CMD_OSC_SET_VOLTAGE_SCALE, channel);
            lua_osc_add_config_float(L, batch, ch_table, &out_index, "voffset",
                                     UI_BACKEND_CMD_OSC_SET_VOLTAGE_OFFSET, channel);
            lua_osc_add_config_float(L, batch, ch_table, &out_index, "trigger_level",
                                     UI_BACKEND_CMD_OSC_SET_TRIGGER_LEVEL, channel);
            lua_osc_add_config_bool(L, batch, ch_table, &out_index, "enabled",
                                    UI_BACKEND_CMD_OSC_SET_CHANNEL_ENABLED, channel);
            lua_osc_add_config_bool(L, batch, ch_table, &out_index, "waveform",
                                    UI_BACKEND_CMD_OSC_SET_WAVEFORM_ENABLED, channel);

            lua_getfield(L, ch_table, "coupling");
            if (!lua_isnil(L, -1)) {
                int32_t coupling;
                if (!lua_bindings_parse_enum(L, -1, OSC_COUPLING_ENUM, &coupling) ||
                    (coupling < 0) || (coupling >= OSC_COUPLING_COUNT)) {
                    lua_pop(L, 2);
                    return lua_bindings_push_error(L, "OSC coupling must be dc/ac/gnd");
                }
                uint32_t seq = 0U;
                ui_backend_result_t result =
                    lua_osc_submit_raw(UI_BACKEND_CMD_OSC_SET_COUPLING, channel, 0U,
                                       0.0f, coupling, (uint32_t)coupling, &seq);
                lua_bindings_batch_add_result(L, batch, &out_index, "coupling", result, seq);
            }
            lua_pop(L, 1);

            lua_getfield(L, ch_table, "probe");
            if (!lua_isnil(L, -1)) {
                lua_Integer probe = luaL_checkinteger(L, -1);
                if ((probe != 1) && (probe != 10)) {
                    lua_pop(L, 2);
                    return lua_bindings_push_error(L, "OSC probe must be 1 or 10");
                }
                uint32_t seq = 0U;
                ui_backend_result_t result =
                    lua_osc_submit_raw(UI_BACKEND_CMD_OSC_SET_INPUT_RANGE, channel, 0U,
                                       0.0f, (int32_t)probe, (uint32_t)probe, &seq);
                lua_bindings_batch_add_result(L, batch, &out_index, "probe", result, seq);
            }
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }

    return 1;
}

static int lua_osc_status(lua_State *L)
{
    return lua_bindings_status(L, "OSC");
}

static int lua_osc_wait(lua_State *L)
{
    return lua_bindings_wait(L, "OSC");
}

void lua_bindings_osc_register(lua_State *L)
{
    static const luaL_Reg osc_funcs[] = {
        {"run", lua_osc_run},
        {"stop", lua_osc_stop},
        {"single", lua_osc_single},
        {"auto", lua_osc_auto},
        {"clear", lua_osc_clear},
        {"default", lua_osc_default},
        {"set_time_scale", lua_osc_set_time_scale},
        {"set_time_offset", lua_osc_set_time_offset},
        {"set_vscale", lua_osc_set_vscale},
        {"set_voffset", lua_osc_set_voffset},
        {"channel", lua_osc_channel},
        {"waveform", lua_osc_waveform},
        {"set_coupling", lua_osc_set_coupling},
        {"set_probe", lua_osc_set_probe},
        {"set_acquire_mode", lua_osc_set_acquire_mode},
        {"set_trigger_mode", lua_osc_set_trigger_mode},
        {"set_trigger_source", lua_osc_set_trigger_source},
        {"set_trigger_slope", lua_osc_set_trigger_slope},
        {"set_trigger_level", lua_osc_set_trigger_level},
        {"measure", lua_osc_measure},
        {"configure", lua_osc_configure},
        {"status", lua_osc_status},
        {"wait", lua_osc_wait},
        {NULL, NULL},
    };

    luaL_newlib(L, osc_funcs);
    lua_setglobal(L, "osc");
}
