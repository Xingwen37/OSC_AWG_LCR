#include "model_osc_toolbar.h"
#include "../common/ui_units.h"
#include "../common/ui_geom.h"
#include "data/osc_data.h"

// 当前选中的工具栏选项
static osc_toolbar_t current_option = OSC_TOOLBAR_VERTICAL;

// 工具栏的可见状态
static bool is_visible = false;

/**
 * 初始化示波器工具栏模型
 */
void model_osc_toolbar_init(void)
{
    current_option = OSC_TOOLBAR_CURSORS;
    is_visible = false;
}

/**
 * 获取当前选中的工具栏选项
 * @return 当前选中的选项类型
 */
osc_toolbar_t model_osc_toolbar_get_selected(void)
{
    return current_option;
}

/**
 * 设置选中的工具栏选项
 * @param option 要选中的选项类型
 */
void model_osc_toolbar_set_selected(osc_toolbar_t option)
{
    if (option >= 0 && option < OSC_TOOLBAR_COUNT) {
        current_option = option;
    }
}

/**
 * 获取工具栏的可见状态
 * @return 工具栏是否可见
 */
bool model_osc_toolbar_get_visible(void)
{
    return is_visible;
}

/**
 * 设置工具栏的可见状态
 * @param visible 工具栏是否可见
 */
void model_osc_toolbar_set_visible(bool visible)
{
    is_visible = visible;
}

/* commit 9：模型只做 dX/dY/freq 的派生计算，AX/AY/BX/BY 物理量由 slider 事件
 * 回调（presenter_osc_wave_display.c::cursor_line_move_event_cb）写入 osc_data。
 * 本函数因此不再读 lv_slider_get_value，也不再 #include lvgl 头。 */
void model_osc_cursor_toolbar_update(void)
{
    osc_state_t s;
    osc_data_snapshot(&s);
    ui_channel_t ch = s.selected_channel;
    if (ch >= UI_CH_COUNT) return;
    if (!s.cursor_enabled[OSC_CURSOR_A] && !s.cursor_enabled[OSC_CURSOR_B]) return;

    float dX = s.cursor_value[ch][OSC_CURSOR_DATA_AX] - s.cursor_value[ch][OSC_CURSOR_DATA_BX];
    float dY = s.cursor_value[ch][OSC_CURSOR_DATA_AY] - s.cursor_value[ch][OSC_CURSOR_DATA_BY];
    osc_data_set_cursor_value(ch, OSC_CURSOR_DATA_DX, dX);
    osc_data_set_cursor_value(ch, OSC_CURSOR_DATA_DY, dY);

    /* 原代码：|dX| < 0.01 时早返回，不更新 freq。这里保持同语义。 */
    if (dX < 0.01f && dX > -0.01f) return;
    osc_data_set_cursor_value(ch, OSC_CURSOR_DATA_F, ui_geom_dx_to_freq(dX));
}
