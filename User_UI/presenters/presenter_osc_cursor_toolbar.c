#include "presenter_osc_cursor_toolbar.h"
#include "../models/model_osc_cursor_toolbar.h"
#include "../models/model_osc_toolbar.h"
#include "views/view_osc_cursor_toolbar.h"
#include "data/osc_data.h"

static void osc_cursor_toolbar_setting_btn_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    osc_cursor_t index = (int)(intptr_t)lv_event_get_user_data(e);

    if (code == LV_EVENT_CLICKED) {
        osc_data_set_cursor_axis(osc_data_get_selected_channel(), index, !osc_data_get_cursor_axis(osc_data_get_selected_channel(), index));
        view_osc_cursor_toolbar_update_axis(index, osc_data_get_cursor_axis(osc_data_get_selected_channel(), index));
    }
}

/**
 * 初始化光标设置presenter
 */
void presenter_osc_cursor_toolbar_init(void)
{
    // 初始化模型
    model_osc_cursor_toolbar_init();

    // 这里可以添加其他初始化逻辑
}

/**
 * 更新光标设置presenter
 */
void presenter_osc_cursor_toolbar_update(void)
{
    // 更新模型
    model_osc_cursor_toolbar_update();

    // 这里可以添加其他更新逻辑
}

void event_init_osc_cursor_toolbar_setting_btn()
{
    lv_obj_add_event_cb(lv_obj_get_child(osc_toolbar_cursors, 2), osc_cursor_toolbar_setting_btn_event_cb, LV_EVENT_ALL, (void *)(uintptr_t)OSC_CURSOR_A);
    lv_obj_add_event_cb(lv_obj_get_child(osc_toolbar_cursors, 5), osc_cursor_toolbar_setting_btn_event_cb, LV_EVENT_ALL, (void *)(uintptr_t)OSC_CURSOR_B);
}
