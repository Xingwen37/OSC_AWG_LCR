#include "bridge/ui_backend_data.h"
#include "data/ui_sync.h"
static ui_backend_osc_numeric_capabilities_t s_osc_capabilities;
static bool s_capabilities_initialized;

static void init_default_osc_capabilities(void)
{
    if (s_capabilities_initialized) return;
    const ui_backend_numeric_range_t voltage_scale = {0.01f, 10.0f, 0.001f};
    const ui_backend_numeric_range_t voltage_value = {-50.0f, 50.0f, 0.001f};
    for (int ch = 0; ch < UI_CH_COUNT; ch++) {
        s_osc_capabilities.voltage_scale[ch] = voltage_scale;
        s_osc_capabilities.voltage_offset[ch] = voltage_value;
        s_osc_capabilities.trigger_level[ch] = voltage_value;
    }
    s_osc_capabilities.time_scale =
        (ui_backend_numeric_range_t){0.000001f, 0.033f, 0.000000001f};
    s_osc_capabilities.time_offset =
        (ui_backend_numeric_range_t){-0.5f, 0.5f, 0.000000001f};
    s_capabilities_initialized = true;
}

void ui_backend_data_init_once(void)
{
    init_default_osc_capabilities();
    osc_data_init_once();
    awg_data_init_once();
    lcr_data_init_once();
}

void ui_backend_data_set_osc_numeric_capabilities(
    const ui_backend_osc_numeric_capabilities_t *capabilities)
{
    if (!capabilities) return;
    UI_LOCK();
    s_osc_capabilities = *capabilities;
    s_capabilities_initialized = true;
    UI_UNLOCK();
}

void ui_backend_data_get_osc_numeric_capabilities(
    ui_backend_osc_numeric_capabilities_t *capabilities)
{
    if (!capabilities) return;
    UI_LOCK();
    *capabilities = s_osc_capabilities;
    UI_UNLOCK();
}

void ui_backend_data_set_osc_measurement(ui_channel_t ch, int data_index, float value)
{
    osc_data_set_meas_value(ch, data_index, value);
}

void ui_backend_data_set_osc_measure_types(ui_channel_t ch, uint16_t meas_types)
{
    osc_data_set_meas_types(ch, meas_types);
}

void ui_backend_data_set_osc_channel_enabled(ui_channel_t ch, bool enabled)
{
    osc_data_set_ch_enabled(ch, enabled);
}

void ui_backend_data_set_osc_waveform_enabled(ui_channel_t ch, bool enabled)
{
    osc_data_set_waveform_enabled(ch, enabled);
}

void ui_backend_data_set_osc_running(bool running)
{
    osc_data_set_running(running);
}

void ui_backend_data_set_osc_acq_status(osc_acq_status_t status)
{
    osc_data_set_acq_status(status);
}

void ui_backend_data_set_osc_time_scale(float scale)
{
    osc_data_set_time_scale(scale);
}

void ui_backend_data_set_osc_time_offset(float offset)
{
    osc_data_set_time_offset(offset);
}

void ui_backend_data_set_osc_display_window(uint32_t start, uint32_t len, float time_scale)
{
    osc_data_set_display_window(start, len, time_scale);
}

void ui_backend_data_clear_osc_display_window(void)
{
    osc_data_clear_display_window();
}

void ui_backend_data_set_osc_voltage_scale(ui_channel_t ch, float scale)
{
    osc_data_set_voltage_scale(ch, scale);
}

void ui_backend_data_set_osc_voltage_offset(ui_channel_t ch, float offset)
{
    osc_data_set_voltage_offset(ch, offset);
}

void ui_backend_data_set_osc_coupling(ui_channel_t ch, osc_coupling_t coupling)
{
    osc_data_set_coupling(ch, coupling);
}

void ui_backend_data_set_osc_probe_x10(ui_channel_t ch, bool x10)
{
    osc_data_set_probe_x10(ch, x10);
}

void ui_backend_data_set_osc_acquire_mode(osc_acquire_mode_t mode)
{
    osc_data_set_acquire_mode(mode);
}

void ui_backend_data_set_osc_trigger_mode(osc_trigger_mode_t mode)
{
    osc_data_set_trigger_mode(mode);
}

void ui_backend_data_set_osc_trigger_source(osc_trigger_source_t source)
{
    osc_data_set_trigger_source(source);
}

void ui_backend_data_set_osc_trigger_slope(osc_trigger_slope_t slope)
{
    osc_data_set_trigger_slope(slope);
}

void ui_backend_data_set_osc_trigger_level(ui_channel_t ch, float level)
{
    osc_data_set_trigger_level(ch, level);
}

uint8_t *ui_backend_data_osc_waveform_back_buffer(ui_channel_t ch)
{
    return osc_data_waveform_back_buffer(ch);
}

void ui_backend_data_osc_waveform_commit(ui_channel_t ch, uint32_t len)
{
    osc_data_waveform_commit(ch, len);
}

void ui_backend_data_set_awg_param(ui_channel_t ch, awg_param_t param, float value)
{
    awg_data_set_data(ch, param, value);
}

void ui_backend_data_set_awg_wave_type(ui_channel_t ch, awg_wave_type_t wave_type)
{
    awg_data_set_wave_type(ch, wave_type);
}

void ui_backend_data_set_awg_channel_enabled(ui_channel_t ch, bool enabled)
{
    awg_data_set_ch_enabled(ch, enabled);
}

void ui_backend_data_set_lcr_measurement(float primary_value,
                                         float q_value,
                                         float d_value,
                                         float esr_ohm,
                                         float z_ohm,
                                         float theta_deg)
{
    lcr_data_set_measurement(primary_value, q_value, d_value, esr_ohm, z_ohm, theta_deg);
}

void ui_backend_data_set_lcr_primary(lcr_primary_t primary)
{
    lcr_data_set_primary(primary);
}

void ui_backend_data_set_lcr_test_freq(float hz)
{
    lcr_data_set_test_freq(hz);
}

void ui_backend_data_set_lcr_test_level(float vrms)
{
    lcr_data_set_test_level(vrms);
}

void ui_backend_data_set_lcr_equiv(lcr_equiv_t equiv)
{
    lcr_data_set_equiv(equiv);
}

void ui_backend_data_set_lcr_range_mode(lcr_range_mode_t mode)
{
    lcr_data_set_range_mode(mode);
}

void ui_backend_data_set_lcr_condition_mode(lcr_condition_mode_t mode)
{
    lcr_data_set_condition_mode(mode);
}

void ui_backend_data_set_lcr_enabled(bool enabled)
{
    lcr_data_set_enabled(enabled);
}
