#include "lua_bindings_lcr.h"

#include <stdint.h>

#include "bridge/ui_backend_cmd.h"
#include "common/ui_lcr_meta.h"
#include "data/lcr_data.h"
#include "lauxlib.h"

static int lua_lcr_push_error(lua_State *L, const char *message)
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

static int lua_lcr_push_result(lua_State *L, ui_backend_result_t result, uint32_t seq)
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

static int lua_lcr_submit(lua_State *L,
                          ui_backend_cmd_type_t type,
                          float value_f32,
                          int32_t value_i32,
                          uint32_t value_u32)
{
    uint32_t seq = 0U;
    ui_backend_result_t result =
        ui_backend_cmd_submit_value_tracked(UI_BACKEND_DOMAIN_LCR,
                                            type,
                                            UI_CH_NONE,
                                            0U,
                                            value_f32,
                                            value_i32,
                                            value_u32,
                                            &seq);
    return lua_lcr_push_result(L, result, seq);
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
        return lua_lcr_push_error(L, "LCR frequency must be positive");
    }

    return lua_lcr_submit(L, UI_BACKEND_CMD_LCR_SET_TEST_FREQ, (float)hz, 0, 0U);
}

static int lua_lcr_set_level(lua_State *L)
{
    lua_Number vrms = luaL_checknumber(L, 1);
    if (vrms <= 0.0) {
        return lua_lcr_push_error(L, "LCR level must be positive");
    }

    return lua_lcr_submit(L, UI_BACKEND_CMD_LCR_SET_TEST_LEVEL, (float)vrms, 0, 0U);
}

static int lua_lcr_read(lua_State *L)
{
    lcr_state_t state;
    lcr_data_snapshot(&state);

    lua_createtable(L, 0, 16);
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "ok");
    lua_pushinteger(L, (lua_Integer)state.version);
    lua_setfield(L, -2, "version");
    lua_pushinteger(L, (lua_Integer)state.primary);
    lua_setfield(L, -2, "primary_id");
    lua_pushstring(L, LCR_PRIMARY_META[state.primary].symbol);
    lua_setfield(L, -2, "primary");
    lua_pushnumber(L, (lua_Number)state.primary_value);
    lua_setfield(L, -2, "primary_value");
    lua_pushnumber(L, (lua_Number)state.q_value);
    lua_setfield(L, -2, "q");
    lua_pushnumber(L, (lua_Number)state.d_value);
    lua_setfield(L, -2, "d");
    lua_pushnumber(L, (lua_Number)state.esr_ohm);
    lua_setfield(L, -2, "esr");
    lua_pushnumber(L, (lua_Number)state.z_ohm);
    lua_setfield(L, -2, "z");
    lua_pushnumber(L, (lua_Number)state.theta_deg);
    lua_setfield(L, -2, "theta");
    lua_pushnumber(L, (lua_Number)state.test_freq_hz);
    lua_setfield(L, -2, "test_freq");
    lua_pushnumber(L, (lua_Number)state.test_level_vrms);
    lua_setfield(L, -2, "test_level");
    lua_pushboolean(L, state.is_enabled);
    lua_setfield(L, -2, "enabled");
    lua_pushstring(L, LCR_EQ_META[state.equiv]);
    lua_setfield(L, -2, "equiv");
    lua_pushstring(L, LCR_RANGE_META[state.range_mode]);
    lua_setfield(L, -2, "range");
    lua_pushstring(L, LCR_COND_META[state.condition_mode]);
    lua_setfield(L, -2, "condition");
    return 1;
}

void lua_bindings_lcr_register(lua_State *L)
{
    static const luaL_Reg lcr_funcs[] = {
        {"enable", lua_lcr_enable},
        {"set_freq", lua_lcr_set_freq},
        {"set_level", lua_lcr_set_level},
        {"read", lua_lcr_read},
        {NULL, NULL},
    };

    luaL_newlib(L, lcr_funcs);
    lua_setglobal(L, "lcr");
}
