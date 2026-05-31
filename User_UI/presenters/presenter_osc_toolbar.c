#include "presenter_osc_toolbar.h"
#include "../models/model_osc_toolbar.h"
#include "../views/view_osc_toolbar.h"
#include "../views/view_osc_navigation.h"
#include "../views/view_osc_wave_display.h"
#include "../models/model_sidebar.h"
#include "../common/ui_osc_meta.h"
#include "data/osc_data.h"
/**
 * 示波器导航栏按钮点击事件回调函数
 * @param e 事件对象
 */
static void osc_navigation_button_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int index = (int)(intptr_t)lv_event_get_user_data(e);

    if (code == LV_EVENT_CLICKED) {
        lv_obj_add_flag(osc_cursor_line[OSC_CURSOR_A][OSC_AXIS_X], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(osc_cursor_line[OSC_CURSOR_B][OSC_AXIS_X], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(osc_cursor_line[OSC_CURSOR_A][OSC_AXIS_Y], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(osc_cursor_line[OSC_CURSOR_B][OSC_AXIS_Y], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(osc_cursor_label[OSC_CURSOR_A][OSC_AXIS_X], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(osc_cursor_label[OSC_CURSOR_B][OSC_AXIS_X], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(osc_cursor_label[OSC_CURSOR_A][OSC_AXIS_Y], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(osc_cursor_label[OSC_CURSOR_B][OSC_AXIS_Y], LV_OBJ_FLAG_HIDDEN);
        osc_data_set_cursor_enabled(OSC_CURSOR_A, false);
        osc_data_set_cursor_enabled(OSC_CURSOR_B, false);
        view_osc_navigation_update();

        // 设置选中的选项
        model_osc_toolbar_set_selected(index);

        // 更新视图
        view_osc_navigation_set_selected(index);
        view_osc_toolbar_switch_view(index);


    }
}


/**
 * 初始化示波器导航栏事件处�?
 */
void event_init_osc_navigation(void)
{
    // 为每个导航按钮添加点击事�?
    for (int i = 0; i < OSC_TOOLBAR_COUNT; i++) {
        lv_obj_add_event_cb(view_osc_navigation_btns[i], osc_navigation_button_event_cb, LV_EVENT_ALL, (void *)(intptr_t)i);
    }
}

/**
 * 处理侧边栏模块切换事�?
 * @param module 新选中的模�?
 */
void handle_sidebar_module_change(ui_sidebar_module_t module)
{
    // 只有在选择OSC模块时显示示波器工具�?
    if (module == UI_SIDEBAR_OSC) {
        model_osc_toolbar_set_visible(true);
    } else {
        model_osc_toolbar_set_visible(false);
    }

    // 更新视图
    view_osc_navigation_update();
    view_osc_toolbar_update();
}
