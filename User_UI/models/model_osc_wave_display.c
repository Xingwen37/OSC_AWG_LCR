#include "model_osc_wave_display.h"
#include "data/osc_data.h"

/* 数据生产已迁至 osc_wave_source；此处只设置波形参数初值。 */

void model_osc_wave_display_init(void)
{
    osc_data_set_time_scale(0.00001f);
    osc_data_set_time_offset(0.0f);
    osc_data_set_voltage_scale(UI_CH_1, 0.5f);
    osc_data_set_voltage_scale(UI_CH_2, 0.5f);
    osc_data_set_voltage_offset(UI_CH_1, 0.0f);
    osc_data_set_voltage_offset(UI_CH_2, 0.0f);
    osc_data_set_waveform_enabled(UI_CH_1, true);
    osc_data_set_waveform_enabled(UI_CH_2, true);
    osc_data_set_running(false);
    osc_data_set_acq_status(OSC_ACQ_STATUS_READY);
}
