#include "model_osc_bottom_bar.h"
#include "common/ui_osc_meta.h"  /* selected_channel 仍属老 helper（commit 9/10 迁移） + 枚举 */
#include "data/osc_data.h"

void model_osc_bottom_bar_init(void)
{
    /* 拥有字段（meas_value/meas_types/ch_enabled/meas_modal_enabled）初值由
     * osc_data_init_once 负责（默认 0 / OSC_MEAS_NONE / false）。
     * selected_channel 仍属老 helper，保持初值为 NONE。 */
    osc_data_set_selected_channel(UI_CH_NONE);
}

static float temp_value = 0;
void model_osc_bottom_bar_update()
{
    osc_data_set_meas_value(UI_CH_1, OSC_MEAS_BTN_FREQ, temp_value);
    osc_data_set_meas_value(UI_CH_2, OSC_MEAS_BTN_FREQ, temp_value);
    temp_value = temp_value + 1;
    if (temp_value == 66666666666)
    {
        temp_value = 0;
    }
    osc_data_set_meas_value(UI_CH_1, OSC_MEAS_BTN_V_MIN, -1.22f);
}
