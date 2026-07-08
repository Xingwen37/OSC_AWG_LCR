#ifndef LUA_BINDINGS_COMMON_H
#define LUA_BINDINGS_COMMON_H

#include <stdbool.h>
#include <stdint.h>

#include "bridge/ui_backend_cmd.h"
#include "common/ui_conf.h"
#include "lua.h"

typedef struct {
    const char *name;
    int32_t value;
} lua_enum_entry_t;

int lua_bindings_push_error(lua_State *L, const char *message);
int lua_bindings_push_result(lua_State *L, ui_backend_result_t result, uint32_t seq);
int lua_bindings_push_status(lua_State *L, const ui_backend_cmd_status_t *status);

bool lua_bindings_check_channel(lua_State *L, int index, ui_channel_t *channel);
bool lua_bindings_opt_channel(lua_State *L, int index, ui_channel_t fallback, ui_channel_t *channel);
bool lua_bindings_parse_enum(lua_State *L, int index, const lua_enum_entry_t *entries,
                             int32_t *value);

ui_backend_result_t lua_bindings_submit(ui_backend_domain_t domain,
                                        ui_backend_cmd_type_t type,
                                        ui_channel_t channel,
                                        uint16_t param_id,
                                        float value_f32,
                                        int32_t value_i32,
                                        uint32_t value_u32,
                                        uint32_t *seq);
int lua_bindings_submit_and_push(lua_State *L,
                                 ui_backend_domain_t domain,
                                 ui_backend_cmd_type_t type,
                                 ui_channel_t channel,
                                 uint16_t param_id,
                                 float value_f32,
                                 int32_t value_i32,
                                 uint32_t value_u32);
int lua_bindings_status(lua_State *L, const char *module_name);
int lua_bindings_wait(lua_State *L, const char *module_name);

/* Pushes the batch result table and returns its absolute stack index. Pass
 * that index to lua_bindings_batch_add_result: callers invoke it while other
 * values (config fields fetched with lua_getfield) still sit on the stack,
 * so the batch table's position must be explicit, not stack-relative. */
int lua_bindings_batch_begin(lua_State *L);
void lua_bindings_batch_add_result(lua_State *L, int batch_index, int *array_index,
                                   const char *name,
                                   ui_backend_result_t result,
                                   uint32_t seq);

#endif /* LUA_BINDINGS_COMMON_H */
