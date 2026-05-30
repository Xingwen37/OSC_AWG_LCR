#include "presenter_oscilloscope_cursors_toolbar.h"
#include "../models/model_oscilloscope_cursors_toolbar.h"
#include "views/view_oscilloscope_cursors_toolbar.h"

static void oscilloscope_cursors_toolbar_setting_buttom_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    cursor_index_t index = (int)(intptr_t)lv_event_get_user_data(e);

    if (code == LV_EVENT_CLICKED) {
        osc_set_cursor_axis(osc_get_selected_channel(), index, !osc_get_cursor_axis(osc_get_selected_channel(), index));
        view_update_oscilloscope_cursor_toolbar_axis(index, osc_get_cursor_axis(osc_get_selected_channel(), index));
    }
}

/**
 * 初始化光标设置presenter
 */
void presenter_oscilloscope_cursors_toolbar_init(void)
{
    // 初始化模型
    model_oscilloscope_cursors_toolbar_init();

    // 这里可以添加其他初始化逻辑
}

/**
 * 更新光标设置presenter
 */
void presenter_oscilloscope_cursors_toolbar_update(void)
{
    // 更新模型
    model_oscilloscope_cursors_toolbar_update();

    // 这里可以添加其他更新逻辑
}

void event_init_oscilloscope_cursors_toolbar_setting_buttom()
{
    lv_obj_add_event_cb(lv_obj_get_child(osc_toolbar_cursors, 2), oscilloscope_cursors_toolbar_setting_buttom_event_cb, LV_EVENT_ALL, (void *)(uintptr_t)CursorA);
    lv_obj_add_event_cb(lv_obj_get_child(osc_toolbar_cursors, 5), oscilloscope_cursors_toolbar_setting_buttom_event_cb, LV_EVENT_ALL, (void *)(uintptr_t)CursorB);
}
