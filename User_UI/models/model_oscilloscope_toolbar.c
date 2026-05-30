#include "model_oscilloscope_toolbar.h"
#include "../common/ui_helpers.h"
#include "views/view_oscilloscope_waveform.h"

// 当前选中的工具栏选项
static osc_toolbar_option_t current_option = OSC_TOOLBAR_VERTICAL;

// 工具栏的可见状态
static bool is_visible = false;

/**
 * 初始化示波器工具栏模型
 */
void model_oscilloscope_toolbar_init(void)
{
    current_option = OSC_TOOLBAR_CURSORS;
    is_visible = false;
}

/**
 * 获取当前选中的工具栏选项
 * @return 当前选中的选项类型
 */
osc_toolbar_option_t model_oscilloscope_toolbar_get_selected(void)
{
    return current_option;
}

/**
 * 设置选中的工具栏选项
 * @param option 要选中的选项类型
 */
void model_oscilloscope_toolbar_set_selected(osc_toolbar_option_t option)
{
    if (option >= 0 && option < OSC_TOOLBAR_COUNT) {
        current_option = option;
    }
}

/**
 * 获取工具栏的可见状态
 * @return 工具栏是否可见
 */
bool model_oscilloscope_toolbar_get_visible(void)
{
    return is_visible;
}

/**
 * 设置工具栏的可见状态
 * @param visible 工具栏是否可见
 */
void model_oscilloscope_toolbar_set_visible(bool visible)
{
    is_visible = visible;
}

void model_update_oscilloscope_cursor_toolbar()
{
    if(osc_get_cursor_enabled(CursorA) || osc_get_cursor_enabled(CursorB))
    {
        osc_set_cursor_data(osc_get_selected_channel(), cursor_AX, (lv_slider_get_value(cursor_slider[CursorA][X]) *10.0 / WAVEFORM_WIDTH - 5) / osc_get_time_scale() + osc_get_time_offset() );
        osc_set_cursor_data(osc_get_selected_channel(), cursor_BX, (lv_slider_get_value(cursor_slider[CursorB][X]) *10.0 / WAVEFORM_WIDTH - 5) / osc_get_time_scale() + osc_get_time_offset());
        osc_set_cursor_data(osc_get_selected_channel(), cursor_AY, ( (lv_slider_get_value(cursor_slider[CursorA][Y])) *10.0 / WAVEFORM_HEIGHT - 5) / osc_get_voltage_scale(osc_get_selected_channel())  + osc_get_voltage_offset(osc_get_selected_channel()));
        osc_set_cursor_data(osc_get_selected_channel(), cursor_BY, ( (lv_slider_get_value(cursor_slider[CursorB][Y])) *10.0 / WAVEFORM_HEIGHT - 5) / osc_get_voltage_scale(osc_get_selected_channel())  + osc_get_voltage_offset(osc_get_selected_channel()));
        osc_set_cursor_data(osc_get_selected_channel(), cursor_dX, osc_get_cursor_data(osc_get_selected_channel(), cursor_AX) - osc_get_cursor_data(osc_get_selected_channel(), cursor_BX));
        osc_set_cursor_data(osc_get_selected_channel(), cursor_dY, osc_get_cursor_data(osc_get_selected_channel(), cursor_AY) - osc_get_cursor_data(osc_get_selected_channel(), cursor_BY));
        if((osc_get_cursor_data(osc_get_selected_channel(),cursor_dX) < 0.01)&&(osc_get_cursor_data(osc_get_selected_channel(),cursor_dX) > -0.01) )
        {
            return;
        }
        osc_set_cursor_data(osc_get_selected_channel(), cursor_f, 1000 / osc_get_cursor_data(osc_get_selected_channel(), cursor_dX));
    }
}
