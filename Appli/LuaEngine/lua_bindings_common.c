#include "lua_bindings_common.h"

#include <stdio.h>
#include <string.h>

#include "lauxlib.h"
#include "lua_engine.h"
#include "lua_time.h"
#include "tx_api.h"

#define LUA_BINDINGS_WAIT_POLL_MS 10U

static const char *status_state_text(ui_backend_cmd_state_t state)
{
    switch (state) {
    case UI_BACKEND_CMD_IDLE:
        return "idle";
    case UI_BACKEND_CMD_PENDING:
        return "pending";
    case UI_BACKEND_CMD_ACKED:
        return "acked";
    case UI_BACKEND_CMD_REJECTED:
        return "rejected";
    case UI_BACKEND_CMD_TIMED_OUT:
        return "timeout";
    default:
        return "unknown";
    }
}

int lua_bindings_push_error(lua_State *L, const char *message)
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

int lua_bindings_push_result(lua_State *L, ui_backend_result_t result, uint32_t seq)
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

int lua_bindings_push_status(lua_State *L, const ui_backend_cmd_status_t *status)
{
    lua_createtable(L, 0, 7);
    lua_pushboolean(L, status->state == UI_BACKEND_CMD_ACKED);
    lua_setfield(L, -2, "ok");
    lua_pushinteger(L, (lua_Integer)status->seq);
    lua_setfield(L, -2, "seq");
    lua_pushstring(L, status_state_text(status->state));
    lua_setfield(L, -2, "state");
    lua_pushinteger(L, (lua_Integer)status->result);
    lua_setfield(L, -2, "result");
    lua_pushinteger(L, (lua_Integer)status->backend_code);
    lua_setfield(L, -2, "backend_code");
    lua_pushnumber(L, (lua_Number)status->actual_value);
    lua_setfield(L, -2, "actual_value");
    lua_pushinteger(L, (lua_Integer)status->updated_ms);
    lua_setfield(L, -2, "updated_ms");
    return 1;
}

bool lua_bindings_check_channel(lua_State *L, int index, ui_channel_t *channel)
{
    if (lua_isinteger(L, index)) {
        lua_Integer ch = lua_tointeger(L, index);
        if ((ch >= 1) && (ch <= UI_CH_COUNT)) {
            *channel = (ui_channel_t)(ch - 1);
            return true;
        }
        return false;
    }

    const char *name = luaL_checkstring(L, index);
    if ((strcmp(name, "ch1") == 0) || (strcmp(name, "CH1") == 0) ||
        (strcmp(name, "1") == 0)) {
        *channel = UI_CH_1;
        return true;
    }
    if ((strcmp(name, "ch2") == 0) || (strcmp(name, "CH2") == 0) ||
        (strcmp(name, "2") == 0)) {
        *channel = UI_CH_2;
        return true;
    }
    return false;
}

bool lua_bindings_opt_channel(lua_State *L, int index, ui_channel_t fallback, ui_channel_t *channel)
{
    if (lua_isnoneornil(L, index)) {
        *channel = fallback;
        return true;
    }
    return lua_bindings_check_channel(L, index, channel);
}

bool lua_bindings_parse_enum(lua_State *L, int index, const lua_enum_entry_t *entries,
                             int32_t *value)
{
    if (lua_isinteger(L, index)) {
        *value = (int32_t)lua_tointeger(L, index);
        return true;
    }

    const char *name = luaL_checkstring(L, index);
    for (const lua_enum_entry_t *entry = entries; entry->name != NULL; entry++) {
        if (strcmp(name, entry->name) == 0) {
            *value = entry->value;
            return true;
        }
    }
    return false;
}

ui_backend_result_t lua_bindings_submit(ui_backend_domain_t domain,
                                        ui_backend_cmd_type_t type,
                                        ui_channel_t channel,
                                        uint16_t param_id,
                                        float value_f32,
                                        int32_t value_i32,
                                        uint32_t value_u32,
                                        uint32_t *seq)
{
    return ui_backend_cmd_submit_value_tracked(domain, type, channel, param_id,
                                               value_f32, value_i32, value_u32,
                                               seq);
}

int lua_bindings_submit_and_push(lua_State *L,
                                 ui_backend_domain_t domain,
                                 ui_backend_cmd_type_t type,
                                 ui_channel_t channel,
                                 uint16_t param_id,
                                 float value_f32,
                                 int32_t value_i32,
                                 uint32_t value_u32)
{
    uint32_t seq = 0U;
    ui_backend_result_t result =
        lua_bindings_submit(domain, type, channel, param_id,
                            value_f32, value_i32, value_u32, &seq);
    return lua_bindings_push_result(L, result, seq);
}

int lua_bindings_status(lua_State *L, const char *module_name)
{
    uint32_t seq = (uint32_t)luaL_checkinteger(L, 1);
    ui_backend_cmd_status_t status;

    if (!ui_backend_cmd_status(seq, &status)) {
        char message[48];
        (void)snprintf(message, sizeof(message), "%s seq not found", module_name);
        return lua_bindings_push_error(L, message);
    }
    return lua_bindings_push_status(L, &status);
}

int lua_bindings_wait(lua_State *L, const char *module_name)
{
    uint32_t seq = (uint32_t)luaL_checkinteger(L, 1);
    uint32_t timeout_ms = (uint32_t)luaL_optinteger(L, 2, 1000);
    uint32_t start_ms = lua_time_ms();
    ui_backend_cmd_status_t status;

    while (1) {
        (void)lua_engine_raise_if_timed_out(L);

        if (!ui_backend_cmd_status(seq, &status)) {
            char message[64];
            (void)snprintf(message, sizeof(message), "%s seq not found", module_name);
            return lua_bindings_push_error(L, message);
        }

        if (status.state != UI_BACKEND_CMD_PENDING) {
            return lua_bindings_push_status(L, &status);
        }

        if ((timeout_ms == 0U) || ((lua_time_ms() - start_ms) >= timeout_ms)) {
            (void)ui_backend_cmd_reject(seq, UI_BACKEND_ERR_TIMEOUT, 0);
            if (!ui_backend_cmd_status(seq, &status)) {
                char message[80];
                (void)snprintf(message, sizeof(message),
                               "%s seq not found after timeout", module_name);
                return lua_bindings_push_error(L, message);
            }
            return lua_bindings_push_status(L, &status);
        }

        tx_thread_sleep(LUA_BINDINGS_WAIT_POLL_MS);
    }
}

int lua_bindings_batch_begin(lua_State *L)
{
    lua_newtable(L);
    return lua_gettop(L);
}

void lua_bindings_batch_add_result(lua_State *L, int batch_index, int *array_index,
                                   const char *name,
                                   ui_backend_result_t result,
                                   uint32_t seq)
{
    /* Callers hold fetched field values on the stack while calling this, so
     * the batch table must be addressed by its absolute index. The old
     * lua_rawseti(L, -2, ...) variant stored into whatever happened to sit
     * below the entry - with `freq = 1000` that was the number 1000, which
     * the VM then dereferenced as a Table* (HardFault at 0x3F0). */
    lua_createtable(L, 0, 4);
    lua_pushstring(L, name);
    lua_setfield(L, -2, "name");
    lua_pushboolean(L, result == UI_BACKEND_OK);
    lua_setfield(L, -2, "ok");
    lua_pushinteger(L, (lua_Integer)seq);
    lua_setfield(L, -2, "seq");
    lua_pushinteger(L, (lua_Integer)result);
    lua_setfield(L, -2, "result");
    lua_rawseti(L, batch_index, (*array_index)++);
}
