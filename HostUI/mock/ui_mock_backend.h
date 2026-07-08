/**
 * @file ui_mock_backend.h
 *
 * PC-simulator replacement for bridge/ui_fpga_backend.c.
 *
 * Consumes the same ui_backend_cmd queue the presenters submit to, acks or
 * rejects with the same semantics as the FPGA backend, and writes results
 * back through ui_backend_data — so the UI behaves exactly as on hardware,
 * just against simulated instruments.
 *
 * Runs from an lv_timer on the LVGL thread (no ThreadX / no worker thread).
 * ui_mock_backend_init() must be called after lv_init() and before/after
 * ui_kernel_init() (order doesn't matter; the command queue is drained
 * periodically).
 */
#ifndef UI_MOCK_BACKEND_H
#define UI_MOCK_BACKEND_H

void ui_mock_backend_init(void);

#endif /* UI_MOCK_BACKEND_H */
