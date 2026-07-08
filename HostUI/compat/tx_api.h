/**
 * @file tx_api.h
 *
 * PC-simulator empty shell for ThreadX's tx_api.h.
 *
 * bridge/ui_fpga_backend.h includes this header only for the ULONG type in
 * the ui_fpga_backend_thread_entry() signature. There is no ThreadX on PC;
 * the mock backend runs from an lv_timer instead of a thread.
 */
#ifndef TX_API_SHIM_H
#define TX_API_SHIM_H

#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned long ULONG;

#define TX_PARAMETER_NOT_USED(p) ((void)(p))

#ifdef __cplusplus
}
#endif

#endif /* TX_API_SHIM_H */
