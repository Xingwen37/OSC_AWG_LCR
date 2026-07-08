#include "lua_bindings_lcr.h"

#include <stdint.h>
#include <string.h>

#include "bridge/ui_backend_cmd.h"
#include "bridge/ui_backend_data.h"
#include "common/ui_lcr_meta.h"
#include "data/lcr_data.h"
#include "lauxlib.h"
#include "lua_bindings_common.h"

static const lua_enum_entry_t LCR_PRIMARY_ENUM[] = {
    {"l", LCR_PRIMARY_L},
    {"L", LCR_PRIMARY_L},
    {"c", LCR_PRIMARY_C},
    {"C", LCR_PRIMARY_C},
    {"r", LCR_PRIMARY_R},
    {"R", LCR_PRIMARY_R},
    {"z", LCR_PRIMARY_Z},
    {"Z", LCR_PRIMARY_Z},
    {NULL, 0},
};

static const lua_enum_entry_t LCR_EQUIV_ENUM[] = {
    {"series", LCR_EQ_SERIES},
    {"ser", LCR_EQ_SERIES},
    {"parallel", LCR_EQ_PARALLEL},
    {"par", LCR_EQ_PARALLEL},
    {NULL, 0},
};

static const lua_enum_entry_t LCR_RANGE_ENUM[] = {
    {"auto", LCR_RANGE_AUTO},
    {"manual", LCR_RANGE_MANUAL},
    {"man", LCR_RANGE_MANUAL},
    {NULL, 0},
};

static const lua_enum_entry_t LCR_CONDITION_ENUM[] = {
    {"auto", LCR_COND_AUTO},
    {"manual", LCR_COND_MANUAL},
    {"man", LCR_COND_MANUAL},
    {NULL, 0},
};

static int lua_lcr_submit(lua_State *L,
                          ui_backend_cmd_type_t type,
                          float value_f32,
                          int32_t value_i32,
                          uint32_t value_u32)
{
    return lua_bindings_submit_and_push(L,
                                        UI_BACKEND_DOMAIN_LCR,
                                        type,
                                        UI_CH_NONE,
                                        0U,
                                        value_f32,
                                        value_i32,
                                        value_u32);
}

static ui_backend_result_t lua_lcr_submit_raw(ui_backend_cmd_type_t type,
                                              float value_f32,
                                              int32_t value_i32,
                                              uint32_t value_u32,
                                              uint32_t *seq)
{
    return lua_bindings_submit(UI_BACKEND_DOMAIN_LCR,
                               type,
                               UI_CH_NONE,
                               0U,
                               value_f32,
                               value_i32,
                               value_u32,
                               seq);
}

static int lua_lcr_enable(lua_State *L)
{
    int enabled = lua_toboolean(L, 1);
    return lua_lcr_submit(L,
                          UI_BACKEND_CMD_LCR_SET_ENABLED,
                          0.0f,
                          enabled ? 1 : 0,
                          enabled ? 1U : 0U);
}

static int lua_lcr_set_freq(lua_State *L)
{
    lua_Number hz = luaL_checknumber(L, 1);
    if (hz <= 0.0) {
        return lua_bindings_push_error(L, "LCR frequency must be positive");
    }

    return lua_lcr_submit(L, UI_BACKEND_CMD_LCR_SET_TEST_FREQ, (float)hz, 0, 0U);
}

static int lua_lcr_set_level(lua_State *L)
{
    lua_Number vrms = luaL_checknumber(L, 1);
    if (vrms <= 0.0) {
        return lua_bindings_push_error(L, "LCR level must be positive");
    }

    return lua_lcr_submit(L, UI_BACKEND_CMD_LCR_SET_TEST_LEVEL, (float)vrms, 0, 0U);
}

static int lua_lcr_set_primary(lua_State *L)
{
    int32_t primary;
    if (!lua_bindings_parse_enum(L, 1, LCR_PRIMARY_ENUM, &primary) ||
        (primary < 0) || (primary >= LCR_PRIMARY_COUNT)) {
        return lua_bindings_push_error(L, "LCR primary must be l/c/r/z");
    }

    return lua_lcr_submit(L, UI_BACKEND_CMD_LCR_SET_PRIMARY,
                          0.0f, primary, (uint32_t)primary);
}

static int lua_lcr_set_equiv(lua_State *L)
{
    int32_t equiv;
    if (!lua_bindings_parse_enum(L, 1, LCR_EQUIV_ENUM, &equiv) ||
        (equiv < 0) || (equiv >= LCR_EQ_COUNT)) {
        return lua_bindings_push_error(L, "LCR equivalent mode must be series/parallel");
    }

    return lua_lcr_submit(L, UI_BACKEND_CMD_LCR_SET_EQUIV,
                          0.0f, equiv, (uint32_t)equiv);
}

static int lua_lcr_set_range(lua_State *L)
{
    int32_t mode;
    if (!lua_bindings_parse_enum(L, 1, LCR_RANGE_ENUM, &mode) ||
        (mode < 0) || (mode >= LCR_RANGE_COUNT)) {
        return lua_bindings_push_error(L, "LCR range must be auto/manual");
    }

    return lua_lcr_submit(L, UI_BACKEND_CMD_LCR_SET_RANGE_MODE,
                          0.0f, mode, (uint32_t)mode);
}

static int lua_lcr_set_condition(lua_State *L)
{
    int32_t mode;
    if (!lua_bindings_parse_enum(L, 1, LCR_CONDITION_ENUM, &mode) ||
        (mode < 0) || (mode >= LCR_COND_COUNT)) {
        return lua_bindings_push_error(L, "LCR condition must be auto/manual");
    }

    return lua_lcr_submit(L, UI_BACKEND_CMD_LCR_SET_CONDITION_MODE,
                          0.0f, mode, (uint32_t)mode);
}

static int lua_lcr_default(lua_State *L)
{
    return lua_lcr_submit(L, UI_BACKEND_CMD_LCR_DEFAULT, 0.0f, 0, 0U);
}

static int lua_lcr_open_cal(lua_State *L)
{
    return lua_lcr_submit(L, UI_BACKEND_CMD_LCR_OPEN_CAL, 0.0f, 0, 0U);
}

static int lua_lcr_short_cal(lua_State *L)
{
    return lua_lcr_submit(L, UI_BACKEND_CMD_LCR_SHORT_CAL, 0.0f, 0, 0U);
}

static void lua_lcr_push_read_snapshot(lua_State *L, const lcr_state_t *state)
{
    lua_createtable(L, 0, 16);
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "ok");
    lua_pushinteger(L, (lua_Integer)state->version);
    lua_setfield(L, -2, "version");
    lua_pushinteger(L, (lua_Integer)state->primary);
    lua_setfield(L, -2, "primary_id");
    lua_pushstring(L, LCR_PRIMARY_META[state->primary].symbol);
    lua_setfield(L, -2, "primary");
    lua_pushnumber(L, (lua_Number)state->primary_value);
    lua_setfield(L, -2, "primary_value");
    lua_pushnumber(L, (lua_Number)state->q_value);
    lua_setfield(L, -2, "q");
    lua_pushnumber(L, (lua_Number)state->d_value);
    lua_setfield(L, -2, "d");
    lua_pushnumber(L, (lua_Number)state->esr_ohm);
    lua_setfield(L, -2, "esr");
    lua_pushnumber(L, (lua_Number)state->z_ohm);
    lua_setfield(L, -2, "z");
    lua_pushnumber(L, (lua_Number)state->theta_deg);
    lua_setfield(L, -2, "theta");
    lua_pushnumber(L, (lua_Number)state->test_freq_hz);
    lua_setfield(L, -2, "test_freq");
    lua_pushnumber(L, (lua_Number)state->test_level_vrms);
    lua_setfield(L, -2, "test_level");
    lua_pushboolean(L, state->is_enabled);
    lua_setfield(L, -2, "enabled");
    lua_pushstring(L, LCR_EQ_META[state->equiv]);
    lua_setfield(L, -2, "equiv");
    lua_pushstring(L, LCR_RANGE_META[state->range_mode]);
    lua_setfield(L, -2, "range");
    lua_pushstring(L, LCR_COND_META[state->condition_mode]);
    lua_setfield(L, -2, "condition");
}

static int lua_lcr_read(lua_State *L)
{
    lcr_state_t state;
    lcr_data_snapshot(&state);
    lua_lcr_push_read_snapshot(L, &state);
    return 1;
}

static float lua_lcr_table_number_or(lua_State *L, int table_index,
                                     const char *field, float fallback)
{
    float value;
    lua_getfield(L, table_index, field);
    value = lua_isnil(L, -1) ? fallback : (float)luaL_checknumber(L, -1);
    lua_pop(L, 1);
    return value;
}

static bool lua_lcr_write_result_key_allowed(const char *key)
{
    return (key != NULL) &&
           ((strcmp(key, "primary") == 0) ||
            (strcmp(key, "primary_value") == 0) ||
            (strcmp(key, "q") == 0) ||
            (strcmp(key, "d") == 0) ||
            (strcmp(key, "esr") == 0) ||
            (strcmp(key, "z") == 0) ||
            (strcmp(key, "theta") == 0));
}

static int lua_lcr_write_result(lua_State *L)
{
    lcr_state_t state;

    luaL_checktype(L, 1, LUA_TTABLE);
    lua_pushnil(L);
    while (lua_next(L, 1) != 0) {
        const char *key;
        if (!lua_isstring(L, -2)) {
            lua_pop(L, 2);
            return lua_bindings_push_error(L, "unknown LCR result field");
        }
        key = lua_tostring(L, -2);
        if (!lua_lcr_write_result_key_allowed(key)) {
            lua_pop(L, 2);
            return lua_bindings_push_error(L, "unknown LCR result field");
        }
        lua_pop(L, 1);
    }

    lcr_data_snapshot(&state);

    lua_getfield(L, 1, "primary");
    if (!lua_isnil(L, -1)) {
        int32_t primary;
        if (!lua_bindings_parse_enum(L, -1, LCR_PRIMARY_ENUM, &primary) ||
            (primary < 0) || (primary >= LCR_PRIMARY_COUNT)) {
            lua_pop(L, 1);
            return lua_bindings_push_error(L, "LCR primary must be l/c/r/z");
        }
        state.primary = (lcr_primary_t)primary;
    }
    lua_pop(L, 1);

    lua_getfield(L, 1, "primary_value");
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        return lua_bindings_push_error(L, "LCR primary_value is required");
    }
    state.primary_value = (float)luaL_checknumber(L, -1);
    lua_pop(L, 1);
    state.q_value = lua_lcr_table_number_or(L, 1, "q", state.q_value);
    state.d_value = lua_lcr_table_number_or(L, 1, "d", state.d_value);
    state.esr_ohm = lua_lcr_table_number_or(L, 1, "esr", state.esr_ohm);
    state.z_ohm = lua_lcr_table_number_or(L, 1, "z", state.z_ohm);
    state.theta_deg = lua_lcr_table_number_or(L, 1, "theta", state.theta_deg);

    ui_backend_data_set_lcr_primary(state.primary);
    ui_backend_data_set_lcr_measurement(state.primary_value,
                                        state.q_value,
                                        state.d_value,
                                        state.esr_ohm,
                                        state.z_ohm,
                                        state.theta_deg);
    lcr_data_snapshot(&state);
    lua_lcr_push_read_snapshot(L, &state);
    return 1;
}

static int lua_lcr_configure(lua_State *L)
{
    int out_index = 1;
    int batch;

    luaL_checktype(L, 1, LUA_TTABLE);
    batch = lua_bindings_batch_begin(L);

    lua_getfield(L, 1, "primary");
    if (!lua_isnil(L, -1)) {
        int32_t primary;
        if (!lua_bindings_parse_enum(L, -1, LCR_PRIMARY_ENUM, &primary) ||
            (primary < 0) || (primary >= LCR_PRIMARY_COUNT)) {
            lua_pop(L, 1);
            return lua_bindings_push_error(L, "LCR primary must be l/c/r/z");
        }
        uint32_t seq = 0U;
        ui_backend_result_t result =
            lua_lcr_submit_raw(UI_BACKEND_CMD_LCR_SET_PRIMARY, 0.0f,
                               primary, (uint32_t)primary, &seq);
        lua_bindings_batch_add_result(L, batch, &out_index, "primary", result, seq);
    }
    lua_pop(L, 1);

    lua_getfield(L, 1, "freq");
    if (!lua_isnil(L, -1)) {
        uint32_t seq = 0U;
        float hz = (float)luaL_checknumber(L, -1);
        ui_backend_result_t result =
            lua_lcr_submit_raw(UI_BACKEND_CMD_LCR_SET_TEST_FREQ, hz, 0, 0U, &seq);
        lua_bindings_batch_add_result(L, batch, &out_index, "freq", result, seq);
    }
    lua_pop(L, 1);

    lua_getfield(L, 1, "level");
    if (!lua_isnil(L, -1)) {
        uint32_t seq = 0U;
        float vrms = (float)luaL_checknumber(L, -1);
        ui_backend_result_t result =
            lua_lcr_submit_raw(UI_BACKEND_CMD_LCR_SET_TEST_LEVEL, vrms, 0, 0U, &seq);
        lua_bindings_batch_add_result(L, batch, &out_index, "level", result, seq);
    }
    lua_pop(L, 1);

    lua_getfield(L, 1, "equiv");
    if (!lua_isnil(L, -1)) {
        int32_t equiv;
        if (!lua_bindings_parse_enum(L, -1, LCR_EQUIV_ENUM, &equiv) ||
            (equiv < 0) || (equiv >= LCR_EQ_COUNT)) {
            lua_pop(L, 1);
            return lua_bindings_push_error(L, "LCR equivalent mode must be series/parallel");
        }
        uint32_t seq = 0U;
        ui_backend_result_t result =
            lua_lcr_submit_raw(UI_BACKEND_CMD_LCR_SET_EQUIV, 0.0f,
                               equiv, (uint32_t)equiv, &seq);
        lua_bindings_batch_add_result(L, batch, &out_index, "equiv", result, seq);
    }
    lua_pop(L, 1);

    lua_getfield(L, 1, "range");
    if (!lua_isnil(L, -1)) {
        int32_t mode;
        if (!lua_bindings_parse_enum(L, -1, LCR_RANGE_ENUM, &mode) ||
            (mode < 0) || (mode >= LCR_RANGE_COUNT)) {
            lua_pop(L, 1);
            return lua_bindings_push_error(L, "LCR range must be auto/manual");
        }
        uint32_t seq = 0U;
        ui_backend_result_t result =
            lua_lcr_submit_raw(UI_BACKEND_CMD_LCR_SET_RANGE_MODE, 0.0f,
                               mode, (uint32_t)mode, &seq);
        lua_bindings_batch_add_result(L, batch, &out_index, "range", result, seq);
    }
    lua_pop(L, 1);

    lua_getfield(L, 1, "condition");
    if (!lua_isnil(L, -1)) {
        int32_t mode;
        if (!lua_bindings_parse_enum(L, -1, LCR_CONDITION_ENUM, &mode) ||
            (mode < 0) || (mode >= LCR_COND_COUNT)) {
            lua_pop(L, 1);
            return lua_bindings_push_error(L, "LCR condition must be auto/manual");
        }
        uint32_t seq = 0U;
        ui_backend_result_t result =
            lua_lcr_submit_raw(UI_BACKEND_CMD_LCR_SET_CONDITION_MODE, 0.0f,
                               mode, (uint32_t)mode, &seq);
        lua_bindings_batch_add_result(L, batch, &out_index, "condition", result, seq);
    }
    lua_pop(L, 1);

    lua_getfield(L, 1, "enabled");
    if (!lua_isnil(L, -1)) {
        int enabled = lua_toboolean(L, -1);
        uint32_t seq = 0U;
        ui_backend_result_t result =
            lua_lcr_submit_raw(UI_BACKEND_CMD_LCR_SET_ENABLED, 0.0f,
                               enabled ? 1 : 0, enabled ? 1U : 0U, &seq);
        lua_bindings_batch_add_result(L, batch, &out_index, "enabled", result, seq);
    }
    lua_pop(L, 1);

    return 1;
}

static int lua_lcr_status(lua_State *L)
{
    return lua_bindings_status(L, "LCR");
}

static int lua_lcr_wait(lua_State *L)
{
    return lua_bindings_wait(L, "LCR");
}

void lua_bindings_lcr_register(lua_State *L)
{
    static const luaL_Reg lcr_funcs[] = {
        {"enable", lua_lcr_enable},
        {"set_freq", lua_lcr_set_freq},
        {"set_level", lua_lcr_set_level},
        {"set_primary", lua_lcr_set_primary},
        {"set_equiv", lua_lcr_set_equiv},
        {"set_range", lua_lcr_set_range},
        {"set_condition", lua_lcr_set_condition},
        {"default", lua_lcr_default},
        {"open_cal", lua_lcr_open_cal},
        {"short_cal", lua_lcr_short_cal},
        {"configure", lua_lcr_configure},
        {"write_result", lua_lcr_write_result},
        {"read", lua_lcr_read},
        {"status", lua_lcr_status},
        {"wait", lua_lcr_wait},
        {NULL, NULL},
    };

    luaL_newlib(L, lcr_funcs);
    lua_setglobal(L, "lcr");
}
