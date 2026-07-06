#ifndef LUA_HEAP_H
#define LUA_HEAP_H

#include <stddef.h>

#include "lua.h"

#ifdef __cplusplus
extern "C" {
#endif

void lua_heap_init(void);
void *lua_heap_alloc(void *ud, void *ptr, size_t osize, size_t nsize);
size_t lua_heap_total(void);
size_t lua_heap_used(void);
size_t lua_heap_free(void);
size_t lua_heap_max_used(void);
int lua_heap_check(void);

#ifdef __cplusplus
}
#endif

#endif /* LUA_HEAP_H */
