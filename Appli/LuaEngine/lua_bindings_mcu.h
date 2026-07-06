#ifndef LUA_BINDINGS_MCU_H
#define LUA_BINDINGS_MCU_H

#include "lua.h"

#ifdef __cplusplus
extern "C" {
#endif

void lua_bindings_mcu_register(lua_State *L);

#ifdef __cplusplus
}
#endif

#endif /* LUA_BINDINGS_MCU_H */
