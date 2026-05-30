#include "models/model_dwm_readout_bar.h"
#include "data/dwm_data.h"

void model_dwm_readout_bar_init(void)
{
    /* 数据层初值由 dwm_data_init_once 负责 */
}

static float temp_value = 0;
void model_update_dwm_readout_bar(void)
{
    dwm_data_set_value(MM_RESISTANCE, temp_value);
    temp_value = (temp_value == 66666666) ? 0 : temp_value + 1;
}
