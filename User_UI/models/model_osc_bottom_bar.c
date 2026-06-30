#include "model_osc_bottom_bar.h"
#include "common/ui_osc_meta.h"  /* selected_channel 仍属老 helper（commit 9/10 迁移） + 枚举 */
#include "data/osc_data.h"

void model_osc_bottom_bar_init(void)
{
    /* 拥有字段（meas_value/meas_types/ch_enabled/meas_modal_enabled）初值由
     * osc_data_init_once 负责（默认 0 / OSC_MEAS_NONE / false）。
     * selected_channel 仍属老 helper，保持初值为 NONE。 */
    osc_data_set_selected_channel(UI_CH_NONE);
    osc_data_set_ch_enabled(UI_CH_1, true);
    osc_data_set_ch_enabled(UI_CH_2, true);
}

/* model_osc_bottom_bar_update —— 当前 stub.
 *
 * 早期实现是一段递增 temp_value 然后 osc_data_set_meas_value 的伪数据,每 100 ms
 * 无脑 bump OSC_GROUP_MEAS version → view 持续重画.等 ADC + 真实测量算法接入后
 * 在这里 commit 真实值.在那之前 update 不做事. */
void model_osc_bottom_bar_update(void)
{
}
