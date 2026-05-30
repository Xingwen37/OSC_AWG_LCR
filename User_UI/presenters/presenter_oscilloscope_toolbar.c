#include "presenter_oscilloscope_toolbar.h"
#include "../models/model_oscilloscope_toolbar.h"
#include "../views/view_oscilloscope_toolbar.h"
#include "../views/view_oscilloscope_navigation.h"
#include "../views/view_oscilloscope_waveform.h"
#include "../models/model_sidebar_navigation.h"
#include "../common/ui_osc_helper.h"
/**
 * 示波器导航栏按钮点击事件回调函数
 * @param e 事件对象
 */
static void oscilloscope_navigation_button_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int index = (int)(intptr_t)lv_event_get_user_data(e);

    if (code == LV_EVENT_CLICKED) {
        lv_obj_add_flag(cursor_line[CursorA][X], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(cursor_line[CursorB][X], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(cursor_line[CursorA][Y], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(cursor_line[CursorB][Y], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(cursor_label[CursorA][X], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(cursor_label[CursorB][X], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(cursor_label[CursorA][Y], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(cursor_label[CursorB][Y], LV_OBJ_FLAG_HIDDEN);
        osc_set_cursor_enabled(CursorA, false);
        osc_set_cursor_enabled(CursorB, false);
        view_update_oscilloscope_navigation();

        // 设置选中的选项
        model_oscilloscope_toolbar_set_selected(index);

        // 更新视图
        view_oscilloscope_navigation_set_selected(index);
        view_oscilloscope_toolbar_switch_view(index);


    }
}


/**
 * 初始化示波器导航栏事件处理
 */
void event_init_oscilloscope_navigation(void)
{
    // 为每个导航按钮添加点击事件
    for (int i = 0; i < OSC_TOOLBAR_COUNT; i++) {
        lv_obj_add_event_cb(osc_nav_buttons[i], oscilloscope_navigation_button_event_cb, LV_EVENT_ALL, (void *)(intptr_t)i);
    }
}

/**
 * 处理侧边栏模块切换事件
 * @param module 新选中的模块
 */
void handle_sidebar_module_change(sidebar_module_t module)
{
    // 只有在选择OSC模块时显示示波器工具栏
    if (module == MODULE_OSCILLOSCOPE) {
        model_oscilloscope_toolbar_set_visible(true);
    } else {
        model_oscilloscope_toolbar_set_visible(false);
    }

    // 更新视图
    view_update_oscilloscope_navigation();
    view_update_oscilloscope_toolbar();
}
