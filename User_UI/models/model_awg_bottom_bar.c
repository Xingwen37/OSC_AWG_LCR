#include "models/model_awg_bottom_bar.h"
#include "common/ui_awg_meta.h"
#include "data/awg_data.h"

void model_awg_bottom_bar_init(void)
{
    // 初始化通道1
    awg_data_set_data(UI_CH_1, AWG_PARAM_FREQ, 0);
    awg_data_set_data(UI_CH_1, AWG_PARAM_VPP, 0);
    awg_data_set_data(UI_CH_1, AWG_PARAM_OFFSET, 0);
    awg_data_set_ch_enabled(UI_CH_1, true);
    awg_data_set_wave_type(UI_CH_1, AWG_WAVE_SINE);

    // 初始化通道2
    awg_data_set_data(UI_CH_2, AWG_PARAM_FREQ, 0);
    awg_data_set_data(UI_CH_2, AWG_PARAM_VPP, 0);
    awg_data_set_data(UI_CH_2, AWG_PARAM_OFFSET, 0);
    awg_data_set_ch_enabled(UI_CH_2, true);
    awg_data_set_wave_type(UI_CH_2, AWG_WAVE_SINE);

    // 设置初始选中通道
    awg_data_set_selected_channel(UI_CH_NONE);

}

void model_awg_bottom_bar_update()
{
    awg_data_set_data(UI_CH_1, AWG_PARAM_FREQ, 3);
    awg_data_set_data(UI_CH_2, AWG_PARAM_FREQ, 9);
}
