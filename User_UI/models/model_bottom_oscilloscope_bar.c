#include "model_bottom_oscilloscope_bar.h"
#include "common/ui_helpers.h"

void model_bottom_oscilloscope_bar_init(void)
{
    // 初始化通道1
    osc_set_data(CHANNEL_1, frequency, 0);
    osc_set_data(CHANNEL_1, voltage_avg, 0);
    osc_set_data(CHANNEL_1, voltage_max, 0);
    osc_set_data(CHANNEL_1, voltage_min, 0);
    osc_set_data(CHANNEL_1, peak_to_peak, 0);
    osc_set_data(CHANNEL_1, up_time, 0);
    osc_set_enabled(CHANNEL_1, false);
    osc_set_meas_types(CHANNEL_1, MEAS_NONE);

    // 初始化通道2
    osc_set_data(CHANNEL_2, frequency, 0);
    osc_set_data(CHANNEL_2, voltage_avg, 0);
    osc_set_data(CHANNEL_2, voltage_max, 0);
    osc_set_data(CHANNEL_2, voltage_min, 0);
    osc_set_data(CHANNEL_2, peak_to_peak, 0);
    osc_set_data(CHANNEL_2, up_time, 0);
    osc_set_enabled(CHANNEL_2, false);
    osc_set_meas_types(CHANNEL_2, MEAS_NONE);

    // 设置初始选中通道
    osc_set_selected_channel(CHANNEL_NONE);

    // 设置初始测量模态状态
    osc_set_meas_modal_enabled(CHANNEL_1, false);
    osc_set_meas_modal_enabled(CHANNEL_2, false);
}

static float temp_value = 0;
void model_update_bottom_oscilloscope_bar()
{
    osc_set_data(CHANNEL_1, frequency, temp_value);
    osc_set_data(CHANNEL_2, frequency, temp_value);
    temp_value = temp_value+1;
    if(temp_value == 66666666666)
    {
        temp_value = 0;
    };
    osc_set_data(CHANNEL_1, voltage_min, -1.22f);

}
