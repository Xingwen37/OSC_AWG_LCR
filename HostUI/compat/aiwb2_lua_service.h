/**
 * @file aiwb2_lua_service.h
 *
 * PC-simulator empty shell for BSP/AiWB2/aiwb2_lua_service.h.
 *
 * views/view_osc_wave_display.c reads g_aiwb2_lua_service_sta_ip for the
 * status label (WiFi IP). There is no WiFi module on PC; the mock backend
 * defines the variable as an empty string so the label just omits the IP.
 * Only the symbols User_UI actually uses are declared here.
 */
#ifndef AIWB2_LUA_SERVICE_SHIM_H
#define AIWB2_LUA_SERVICE_SHIM_H

#ifdef __cplusplus
extern "C" {
#endif

/* Parsed STA IP in dotted-quad form; empty string until WiFi is up. */
extern volatile char g_aiwb2_lua_service_sta_ip[16];

#ifdef __cplusplus
}
#endif

#endif /* AIWB2_LUA_SERVICE_SHIM_H */
