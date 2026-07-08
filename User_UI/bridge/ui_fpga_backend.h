#ifndef UI_FPGA_BACKEND_H
#define UI_FPGA_BACKEND_H

#include "fpga_axil.h"
#include "tx_api.h"
#include <stdint.h>

typedef struct {
    fpga_axil_bus_id_t default_bus;
    fpga_axil_bus_id_t awg_bus;
    fpga_axil_bus_id_t osc_bus;
    fpga_axil_bus_id_t dac_bus;
} ui_fpga_backend_config_t;

typedef enum {
    UI_FPGA_BACKEND_STATUS_STOPPED = 0,
    UI_FPGA_BACKEND_STATUS_INIT,
    UI_FPGA_BACKEND_STATUS_READY,
    UI_FPGA_BACKEND_STATUS_ERROR
} ui_fpga_backend_status_t;

extern volatile uint32_t g_ui_fpga_backend_ticks;
extern volatile uint32_t g_ui_fpga_backend_status;
extern volatile uint32_t g_ui_fpga_backend_last_error;
extern volatile uint32_t g_ui_fpga_backend_last_hal_status;
extern volatile uint32_t g_ui_fpga_backend_last_cmd_seq;
extern volatile uint32_t g_ui_fpga_backend_last_reject_seq;
extern volatile uint32_t g_ui_fpga_backend_last_reject_error;
extern volatile uint32_t g_ui_fpga_backend_last_reject_scope_status;
extern volatile uint32_t g_ui_fpga_backend_last_reject_scope_count;
extern volatile uint32_t g_ui_fpga_backend_last_reject_single_ms;
extern volatile uint32_t g_ui_fpga_backend_fpga_id;
extern volatile uint32_t g_ui_fpga_backend_fpga_id_valid;
extern volatile uint32_t g_ui_fpga_backend_fpga_version;
extern volatile uint32_t g_ui_fpga_backend_fpga_version_valid;
extern volatile uint32_t g_ui_fpga_backend_selected_bus;
extern volatile uint32_t g_ui_fpga_backend_probe_bus;
extern volatile uint32_t g_ui_fpga_backend_probe_attempts;
extern volatile uint32_t g_ui_fpga_backend_probe_debug[12];
extern volatile uint32_t g_ui_fpga_backend_sample_clock_hz;
extern volatile uint32_t g_ui_fpga_backend_sample_clock_valid;

void ui_fpga_backend_config_default(ui_fpga_backend_config_t *config);
void ui_fpga_backend_set_config(const ui_fpga_backend_config_t *config);
void ui_fpga_backend_thread_entry(ULONG id);

#endif /* UI_FPGA_BACKEND_H */
