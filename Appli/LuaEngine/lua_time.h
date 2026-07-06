#ifndef LUA_TIME_H
#define LUA_TIME_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void lua_time_init(void);
uint32_t lua_time_ms(void);
void lua_time_tim4_period_elapsed_from_isr(void);

#ifdef __cplusplus
}
#endif

#endif /* LUA_TIME_H */
