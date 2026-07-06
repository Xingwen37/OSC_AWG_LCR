#ifndef LUA_SERVICE_H
#define LUA_SERVICE_H

#include "tx_api.h"
#include "lua_engine.h"

#ifdef __cplusplus
extern "C" {
#endif

UINT lua_service_start(void);
UINT lua_service_run_file(const char *path);
UINT lua_service_run_default_file(void);
UINT lua_service_run_builtin_self_test(void);
void lua_service_request_stop(void);
void lua_service_get_stats(lua_engine_stats_t *stats);

#ifdef __cplusplus
}
#endif

#endif /* LUA_SERVICE_H */
