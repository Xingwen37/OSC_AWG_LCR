#include "models/model_dwm_bottom_bar.h"
#include "data/dwm_data.h"

void model_dwm_bottom_bar_init(void)
{
    /* 数据层初值由 dwm_data_init_once 负责；本函数保留为业务派生入口 */
}

/* model_dwm_bottom_bar_update —— 当前 stub.
 *
 * 同 model_osc_bottom_bar_update:早期 temp_value++ 伪数据每 100 ms bump
 * dwm_data version 触发 view 重画.等 LCR 测量路径接入后再 commit 真实值. */
void model_dwm_bottom_bar_update(void)
{
}
