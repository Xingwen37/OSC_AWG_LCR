#include "models/model_awg_channel_bar.h"
#include "data/awg_data.h"
#include "common/ui_awg_types.h"

void model_awg_channel_bar_init(void)
{
    for (int ch = 0; ch < CHANNEL_COUNT; ch++) {
        awg_data_set_value(ch, Frequency,    0);
        awg_data_set_value(ch, Peak_to_peak, 0);
        awg_data_set_value(ch, Offset,       0);
        awg_data_set_ch_enabled(ch, true);
        awg_data_set_wave_type(ch, SINE_WAVE);
    }
    awg_data_set_selected_channel(CHANNEL_NONE);
}

void model_update_awg_channel_bar(void)
{
    awg_data_set_value(CHANNEL_1, Frequency, 3);
    awg_data_set_value(CHANNEL_2, Frequency, 9);
}
