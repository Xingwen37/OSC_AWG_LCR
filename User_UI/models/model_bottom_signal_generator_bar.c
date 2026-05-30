#include "models/model_bottom_signal_generator_bar.h"
#include "common/ui_awg_helper.h"

void model_bottom_signal_generator_bar_init(void)
{
    // 初始化通道1
    awg_set_data(CHANNEL_1, Frequency, 0);
    awg_set_data(CHANNEL_1, Peak_to_peak, 0);
    awg_set_data(CHANNEL_1, Offset, 0);
    awg_set_enabled(CHANNEL_1, true);
    awg_set_wave_type(CHANNEL_1, SINE_WAVE);

    // 初始化通道2
    awg_set_data(CHANNEL_2, Frequency, 0);
    awg_set_data(CHANNEL_2, Peak_to_peak, 0);
    awg_set_data(CHANNEL_2, Offset, 0);
    awg_set_enabled(CHANNEL_2, true);
    awg_set_wave_type(CHANNEL_2, SINE_WAVE);

    // 设置初始选中通道
    awg_set_selected_channel(CHANNEL_NONE);

}

void model_update_bottom_signal_generator_bar()
{
    awg_set_data(CHANNEL_1, Frequency, 3);
    awg_set_data(CHANNEL_2, Frequency, 9);
}
