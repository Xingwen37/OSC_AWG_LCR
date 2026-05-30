#include "view_oscilloscope_vertical_toolbar.h"
#include "../common/ui_helpers.h"

/**
 * 创建设置界面容器
 * @param parent 父容器
 * @return 创建的设置界面容器
 */
static lv_obj_t * create_settings_container(lv_obj_t * parent)
{
    lv_obj_t * container = lv_obj_create(parent);
    lv_obj_set_size(container, 140, 360);
    lv_obj_set_style_bg_color(container, lv_color_hex(UI_COLOR_BG_PANEL), 0);
    lv_obj_set_style_border_color(container, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_set_style_border_width(container, 0, 0);
    lv_obj_set_style_pad_all(container, 0,0);
    lv_obj_set_style_radius(container, 0, 0);
    lv_obj_align(container, LV_ALIGN_TOP_LEFT, 0, 0);

    lv_obj_remove_flag(container, LV_OBJ_FLAG_SCROLLABLE);
    return container;
}

/**
 * 创建垂直设置界面
 * @param parent 父容器
 * @return 创建的垂直设置界面容器
 */
lv_obj_t * view_create_osc_toolbar_vertical(lv_obj_t * parent)
{
    lv_obj_t * container = create_settings_container(parent);

    return container;
}

/**
 * 更新垂直工具栏视图
 * @param container 工具栏容器
 */
void view_update_oscilloscope_vertical_toolbar(lv_obj_t * container)
{
    // 预留垂直工具栏更新逻辑（如刻度、单位刷新）
}
