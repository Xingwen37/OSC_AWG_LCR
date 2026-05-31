#include "ui_osc_meta.h"
#include "data/osc_data.h"

/* commit 12 起：本文件只保留两张 OSC META 表与 selected_channel 色查询。
 * 所有 getter/setter 已迁到 data/osc_data.{c,h}，老 shim 已删除。 */

osc_meas_meta_t OSC_MEAS_META[] = {
    {OSC_MEAS_FREQ,     UI_MEAS_TYPE_FREQ, "Freq"},
    {OSC_MEAS_V_MIN,    UI_MEAS_TYPE_VOLT, "Min"},
    {OSC_MEAS_V_MAX,    UI_MEAS_TYPE_VOLT, "Max"},
    {OSC_MEAS_V_AVG,    UI_MEAS_TYPE_VOLT, "Avg"},
    {OSC_MEAS_V_PP,     UI_MEAS_TYPE_VOLT, "Vpp"},
    {OSC_MEAS_UP_TIME,   UI_MEAS_TYPE_TIME, "Up Time"},
    {OSC_MEAS_DOWN_TIME, UI_MEAS_TYPE_TIME, "Down Time"},
    {OSC_MEAS_DUTY,     UI_MEAS_TYPE_PCT,  "Duty"},
};

osc_cursor_meta_t OSC_CURSOR_META[] = {
    {UI_MEAS_TYPE_TIME, "AX"},
    {UI_MEAS_TYPE_VOLT, "AY"},
    {UI_MEAS_TYPE_TIME, "BX"},
    {UI_MEAS_TYPE_VOLT, "BY"},
    {UI_MEAS_TYPE_TIME, "dX"},
    {UI_MEAS_TYPE_VOLT, "dY"},
    {UI_MEAS_TYPE_FREQ, "1/dX"},
};

uint32_t osc_selected_channel_color_get(void)
{
    ui_channel_t ch = osc_data_get_selected_channel();
    if (ch == UI_CH_NONE) return UI_COLOR_BTN_DIM;
    return ch == UI_CH_1 ? UI_OSC_COLOR_CH1 : UI_OSC_COLOR_CH2;
}

uint32_t osc_selected_channel_color_dim_get(void)
{
    ui_channel_t ch = osc_data_get_selected_channel();
    if (ch == UI_CH_NONE) return UI_COLOR_BTN_DIM;
    return ch == UI_CH_1 ? UI_OSC_COLOR_CH1_DIM : UI_OSC_COLOR_CH2_DIM;
}
