#include "presenter_osc_toolbar_panel.h"
#include "../models/model_osc_toolbar_panel.h"
#include "../views/view_osc_toolbar_panel.h"
#include "../views/view_osc_toolbar_tabs.h"
#include "../views/view_osc_main_area.h"
#include "../models/model_module_switcher.h"
#include "../common/ui_osc_types.h"
#include "data/osc_data.h"
/**
 * 示波器导航栏按钮点击事件回调函数
 * @param e 事件对象
 */
static void osc_toolbar_tabs_button_event_cb(lv_event_t *e)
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
        osc_data_set_cursor_enabled(CursorA, false);
        osc_data_set_cursor_enabled(CursorB, false);
        view_update_osc_toolbar_tabs();

        // 设置选中的选项
        model_osc_toolbar_panel_set_selected(index);

        // 更新视图
        view_osc_toolbar_tabs_set_selected(index);
        view_osc_toolbar_panel_switch_view(index);


    }
}


/**
 * 初始化示波器导航栏事件处理
 */
void event_init_osc_toolbar_tabs(void)
{
    // 为每个导航按钮添加点击事件
    for (int i = 0; i < OSC_TOOLBAR_COUNT; i++) {
        lv_obj_add_event_cb(osc_toolbar_tab_buttons[i], osc_toolbar_tabs_button_event_cb, LV_EVENT_ALL, (void *)(intptr_t)i);
    }
}

/**
 * 处理侧边栏模块切换事件
 * @param module 新选中的模块
 */
void handle_module_change(module_id_t module)
{
    // 只有在选择OSC模块时显示示波器工具栏
    if (module == MODULE_OSCILLOSCOPE) {
        model_osc_toolbar_panel_set_visible(true);
    } else {
        model_osc_toolbar_panel_set_visible(false);
    }

    // 更新视图
    view_update_osc_toolbar_tabs();
    view_update_osc_toolbar_panel();
}
