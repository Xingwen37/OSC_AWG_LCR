#ifndef UI_BACKEND_DATA_H
#define UI_BACKEND_DATA_H

#include "common/ui_awg_meta.h"
#include "common/ui_lcr_meta.h"
#include "data/awg_data.h"
#include "data/lcr_data.h"
#include "data/osc_data.h"
#include <stdint.h>

typedef struct {
    float minimum;
    float maximum;
    float resolution;
} ui_backend_numeric_range_t;

typedef struct {
    ui_backend_numeric_range_t voltage_scale[UI_CH_COUNT];
    ui_backend_numeric_range_t voltage_offset[UI_CH_COUNT];
    ui_backend_numeric_range_t trigger_level[UI_CH_COUNT];
    ui_backend_numeric_range_t time_scale;
    ui_backend_numeric_range_t time_offset;
} ui_backend_osc_numeric_capabilities_t;

/* Backend-owned display cache API.
 * The backend writes measured/actual state here; GUI views read data-layer snapshots.
 * Presenters should use ui_backend_cmd for hardware control intent instead of treating
 * these setters as command delivery.
 */

void ui_backend_data_init_once(void);
void ui_backend_data_set_osc_numeric_capabilities(
    const ui_backend_osc_numeric_capabilities_t *capabilities);
void ui_backend_data_get_osc_numeric_capabilities(
    ui_backend_osc_numeric_capabilities_t *capabilities);

void ui_backend_data_set_osc_measurement(ui_channel_t ch, int data_index, float value);
void ui_backend_data_set_osc_measure_types(ui_channel_t ch, uint16_t meas_types);
void ui_backend_data_set_osc_channel_enabled(ui_channel_t ch, bool enabled);
void ui_backend_data_set_osc_waveform_enabled(ui_channel_t ch, bool enabled);
void ui_backend_data_set_osc_running(bool running);
void ui_backend_data_set_osc_acq_status(osc_acq_status_t status);
void ui_backend_data_set_osc_time_scale(float scale);
void ui_backend_data_set_osc_time_offset(float offset);
void ui_backend_data_set_osc_display_window(uint32_t start, uint32_t len, float time_scale);
void ui_backend_data_clear_osc_display_window(void);
void ui_backend_data_set_osc_voltage_scale(ui_channel_t ch, float scale);
void ui_backend_data_set_osc_voltage_offset(ui_channel_t ch, float offset);
void ui_backend_data_set_osc_coupling(ui_channel_t ch, osc_coupling_t coupling);
void ui_backend_data_set_osc_probe_x10(ui_channel_t ch, bool x10);
void ui_backend_data_set_osc_acquire_mode(osc_acquire_mode_t mode);
void ui_backend_data_set_osc_trigger_mode(osc_trigger_mode_t mode);
void ui_backend_data_set_osc_trigger_source(osc_trigger_source_t source);
void ui_backend_data_set_osc_trigger_slope(osc_trigger_slope_t slope);
void ui_backend_data_set_osc_trigger_level(ui_channel_t ch, float level);
uint8_t *ui_backend_data_osc_waveform_back_buffer(ui_channel_t ch);
void ui_backend_data_osc_waveform_commit(ui_channel_t ch, uint32_t len);

void ui_backend_data_set_awg_param(ui_channel_t ch, awg_param_t param, float value);
void ui_backend_data_set_awg_wave_type(ui_channel_t ch, awg_wave_type_t wave_type);
void ui_backend_data_set_awg_channel_enabled(ui_channel_t ch, bool enabled);

void ui_backend_data_set_lcr_measurement(float primary_value,
                                         float q_value,
                                         float d_value,
                                         float esr_ohm,
                                         float z_ohm,
                                         float theta_deg);
void ui_backend_data_set_lcr_primary(lcr_primary_t primary);
void ui_backend_data_set_lcr_test_freq(float hz);
void ui_backend_data_set_lcr_test_level(float vrms);
void ui_backend_data_set_lcr_equiv(lcr_equiv_t equiv);
void ui_backend_data_set_lcr_range_mode(lcr_range_mode_t mode);
void ui_backend_data_set_lcr_condition_mode(lcr_condition_mode_t mode);
void ui_backend_data_set_lcr_enabled(bool enabled);

#endif /* UI_BACKEND_DATA_H */
