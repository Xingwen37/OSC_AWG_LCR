#include "presenter_osc_cursors_panel.h"
#include "../models/model_osc_cursors_panel.h"
#include "views/view_osc_cursors_panel.h"
#include "data/osc_data.h"

static void osc_cursors_panel_setting_buttom_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    cursor_index_t index = (int)(intptr_t)lv_event_get_user_data(e);

    if (code == LV_EVENT_CLICKED) {
        osc_state_t s; osc_data_snapshot(&s);
        channel_index_t ch = s.selected_channel;
        if (ch >= CHANNEL_COUNT) return;
        axis_t new_axis = !s.cursor_axis[ch][index];
        osc_data_set_cursor_axis(ch, index, new_axis);
        view_update_osc_cursors_panel_axis(index, new_axis);
    }
}

/**
 * 初始化光标设置presenter
 */
void presenter_osc_cursors_panel_init(void)
{
    // 初始化模型
    model_osc_cursors_panel_init();

    // 这里可以添加其他初始化逻辑
}

/**
 * 更新光标设置presenter
 */
void presenter_osc_cursors_panel_update(void)
{
    // 更新模型
    model_osc_cursors_panel_update();

    // 这里可以添加其他更新逻辑
}

void event_init_osc_cursors_panel()
{
    lv_obj_add_event_cb(lv_obj_get_child(osc_cursors_panel_obj, 2), osc_cursors_panel_setting_buttom_event_cb, LV_EVENT_ALL, (void *)(uintptr_t)CursorA);
    lv_obj_add_event_cb(lv_obj_get_child(osc_cursors_panel_obj, 5), osc_cursors_panel_setting_buttom_event_cb, LV_EVENT_ALL, (void *)(uintptr_t)CursorB);
}
