#include "model_osc_channel_bar.h"
#include "data/osc_data.h"
#include "common/ui_osc_types.h"  /* MEAS_NONE / 枚举 */

void model_osc_channel_bar_init(void)
{
    /* CH1 */
    for (int i = 0; i < OSC_MEAS_IDX_COUNT; i++) osc_data_set_meas_value(CHANNEL_1, i, 0);
    osc_data_set_meas_bar_enabled(CHANNEL_1, false);
    osc_data_set_meas_types(CHANNEL_1, MEAS_NONE);

    /* CH2 */
    for (int i = 0; i < OSC_MEAS_IDX_COUNT; i++) osc_data_set_meas_value(CHANNEL_2, i, 0);
    osc_data_set_meas_bar_enabled(CHANNEL_2, false);
    osc_data_set_meas_types(CHANNEL_2, MEAS_NONE);

    osc_data_set_selected_channel(CHANNEL_NONE);

    osc_data_set_meas_modal_enabled(CHANNEL_1, false);
    osc_data_set_meas_modal_enabled(CHANNEL_2, false);
}

static float temp_value = 0;
void model_update_osc_channel_bar(void)
{
    osc_data_set_meas_value(CHANNEL_1, OSC_IDX_FREQ, temp_value);
    osc_data_set_meas_value(CHANNEL_2, OSC_IDX_FREQ, temp_value);
    temp_value = (temp_value == 66666666666.0f) ? 0 : temp_value + 1;
    osc_data_set_meas_value(CHANNEL_1, OSC_IDX_V_MIN, -1.22f);
}
