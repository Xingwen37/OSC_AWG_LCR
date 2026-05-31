#include "presenter_sidebar.h"
#include "../models/model_sidebar.h"
#include "../views/view_sidebar.h"
#include "presenter_osc_toolbar.h"

/**
 * 导航栏按钮点击事件回调函数
 * @param e 事件对象
 */
static void sidebar_navigation_button_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *btn = lv_event_get_target(e);
    int index = (int)(intptr_t)lv_event_get_user_data(e);

    if (code == LV_EVENT_CLICKED) {
        // 设置选中的模块
        model_sidebar_set_selected(index);

        // 更新视图
        view_sidebar_set_selected(index);

        view_sidebar_update();

        // 处理模块切换事件
        handle_sidebar_module_change(index);
    }
}

/**
 * 初始化导航栏事件处理
 */
void event_init_sidebar(void)
{
    // 为每个导航按钮添加点击事件
    for (int i = 0; i < UI_SIDEBAR_COUNT; i++) {
        lv_obj_add_event_cb(view_sidebar_navigation_btns[i], sidebar_navigation_button_event_cb, LV_EVENT_ALL, (void *)(intptr_t)i);
    }
}
