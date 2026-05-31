#include "models/model_dwm_bottom_bar.h"
#include "data/dwm_data.h"

void model_dwm_bottom_bar_init(void)
{
    /* 数据层初值由 dwm_data_init_once 负责；本函数保留为业务派生入口 */
}

static float temp_value = 0;
void model_dwm_bottom_bar_update(void)
{
    dwm_data_set_value(DWM_MEAS_RES, temp_value);
    temp_value = (temp_value == 66666666) ? 0 : temp_value + 1;
}
