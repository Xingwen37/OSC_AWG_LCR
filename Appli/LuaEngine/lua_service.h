#ifndef LUA_SERVICE_H
#define LUA_SERVICE_H

#include <stdbool.h>

#include "tx_api.h"
#include "lua_config.h"
#include "lua_engine.h"

#ifdef __cplusplus
extern "C" {
#endif

UINT lua_service_start(void);
UINT lua_service_run_file(const char *path);
UINT lua_service_run_file_ex(const char *path, uint32_t timeout_ms);
UINT lua_service_run_default_file(void);
UINT lua_service_run_builtin_self_test(void);
void lua_service_request_stop(void);
void lua_service_get_stats(lua_engine_stats_t *stats);
uint32_t lua_service_get_history_count(void);
int lua_service_get_history(uint32_t index, lua_engine_history_record_t *record);
void lua_service_get_config(lua_config_t *config);
FRESULT lua_service_set_autorun(bool enabled);
FRESULT lua_service_set_default_script(const char *path);
UINT lua_service_request_run_next(const char *path, uint32_t timeout_ms);

#ifdef __cplusplus
}
#endif

#endif /* LUA_SERVICE_H */
