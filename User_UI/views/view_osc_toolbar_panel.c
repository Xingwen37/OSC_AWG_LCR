#include "view_osc_toolbar_panel.h"
#include "../common/ui_units.h"
#include "../models/model_osc_toolbar_panel.h"
#include "view_osc_cursors_panel.h"
#include "view_osc_vertical_settings.h"
#include "view_osc_horizontal_settings.h"
#include "view_osc_trigger_settings.h"
#include "../views/view_osc_main_area.h"
#include "core/ui_module.h"
#include "data/osc_data.h"

// 示波器二级工具栏组件
lv_obj_t * view_osc_toolbar_panel;
lv_obj_t * osc_vertical_settings_obj;
lv_obj_t * osc_horizontal_settings_obj;
lv_obj_t * osc_trigger_settings_obj;
lv_obj_t * osc_button_quick_actions[quick_actions_count];

const char * quick_action_labels[quick_actions_count] = {
    "AUTO",
    "SINGLE",
    "RUN\nSTOP",
    "CLEAR",
    "DEFAULT"
};

static lv_obj_t * quick_action_button_create(lv_obj_t * parent, int quick_action , int32_t size_x, int32_t size_y, int32_t x, int32_t y, int32_t y_pos)
{
    lv_obj_t * btn = lv_btn_create(parent);
    lv_obj_set_size(btn, size_x, size_y);
    lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COLOR_BG_PANEL), 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(UI_COLOR_BTN_DIM), 0);
    lv_obj_set_style_border_width(btn, 2, 0);
    lv_obj_set_style_shadow_opa(btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(btn, 3, 0);

    lv_obj_t * btn_label = lv_label_create(btn);
    if(quick_action == AUTO)
    {
    lv_obj_set_style_text_font(btn_label, &lv_font_montserrat_20, 0);
    }
    lv_label_set_text(btn_label, quick_action_labels[quick_action]);
    lv_obj_set_style_text_color(btn_label, lv_color_hex(UI_BTN_COLOR_WHITE), 0);
    lv_obj_align(btn_label, LV_ALIGN_TOP_MID, 0,  -3 - y_pos);

    lv_obj_align(btn, LV_ALIGN_TOP_MID, x, y - 18);
    return btn;
}

/**
 * 初始化示波器二级工具栏视图
 * @param screen 父屏幕对象
 */
void view_osc_toolbar_panel_init(lv_obj_t * screen)
{
    // 创建工具栏主容器
    view_osc_toolbar_panel = lv_obj_create(screen);
    lv_obj_set_size(view_osc_toolbar_panel, 150, 360);
    lv_obj_set_style_pad_left(view_osc_toolbar_panel, 0,0);
    lv_obj_set_style_pad_right(view_osc_toolbar_panel, 0,0);

    lv_obj_set_style_bg_color(view_osc_toolbar_panel, lv_color_hex(UI_COLOR_BG_PANEL), 0);
    lv_obj_set_style_border_color(view_osc_toolbar_panel, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_set_style_border_width(view_osc_toolbar_panel, 1, 0);
    lv_obj_set_style_radius(view_osc_toolbar_panel, 2, 0);
    // 定位在示波器导航栏的左侧
    lv_obj_align(view_osc_toolbar_panel, LV_ALIGN_TOP_RIGHT, -30, 2);
    lv_obj_remove_flag(view_osc_toolbar_panel, LV_OBJ_FLAG_SCROLLABLE);
    // 创建各个设置界面
    osc_vertical_settings_obj = view_create_osc_vertical_settings(view_osc_toolbar_panel);
    osc_horizontal_settings_obj = view_create_osc_horizontal_settings(view_osc_toolbar_panel);
    osc_trigger_settings_obj = view_create_osc_trigger_settings(view_osc_toolbar_panel);
    osc_cursors_panel_obj = view_create_osc_cursors_panel(view_osc_toolbar_panel);

    // 创建快捷功能按键
    osc_button_quick_actions[AUTO] = quick_action_button_create(view_osc_toolbar_panel, AUTO, 140, 40, 0, 0, 0);
    osc_button_quick_actions[SINGLE] = quick_action_button_create(view_osc_toolbar_panel, SINGLE, 68, 33, -35, 41 , 0);
    osc_button_quick_actions[RUN_STOP] = quick_action_button_create(view_osc_toolbar_panel, RUN_STOP, 68, 33, 35, 41 , 10);
    osc_button_quick_actions[CLEAR] = quick_action_button_create(view_osc_toolbar_panel, CLEAR, 68, 33, -35, 75,0);
    osc_button_quick_actions[DEFAULT] = quick_action_button_create(view_osc_toolbar_panel, DEFAULT, 68, 33, 35, 75,0);

    // 默认隐藏
    view_osc_toolbar_panel_set_visible(false);
}

/**
 * 更新示波器二级工具栏视图
 */
void view_update_osc_toolbar_panel(void)
{
    // 获取当前选中的选项
    osc_toolbar_option_t selected = model_osc_toolbar_panel_get_selected();

    // 切换到对应的设置界面
    view_osc_toolbar_panel_switch_view(selected);

    // 更新可见状态
    bool visible = model_osc_toolbar_panel_get_visible();
    view_osc_toolbar_panel_set_visible(visible);
}

/**
 * 设置工具栏的可见状态
 * @param visible 是否可见
 */
void view_osc_toolbar_panel_set_visible(bool visible)
{
    if (visible) {
        lv_obj_clear_flag(view_osc_toolbar_panel, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(view_osc_toolbar_panel, LV_OBJ_FLAG_HIDDEN);
    }
}

/**
 * 切换到指定的设置界面
 * @param option 要切换到的选项类型
 */
void view_osc_toolbar_panel_switch_view(osc_toolbar_option_t option)
{
    // 隐藏所有设置界面
    lv_obj_add_flag(osc_vertical_settings_obj, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_horizontal_settings_obj, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_trigger_settings_obj, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursors_panel_obj, LV_OBJ_FLAG_HIDDEN);

    // 显示选中的设置界面
    switch (option) {
        case OSC_TOOLBAR_VERTICAL:
            lv_obj_clear_flag(osc_vertical_settings_obj, LV_OBJ_FLAG_HIDDEN);
            view_update_osc_vertical_settings(osc_vertical_settings_obj);
            break;
        case OSC_TOOLBAR_HORIZONTAL:
            lv_obj_clear_flag(osc_horizontal_settings_obj, LV_OBJ_FLAG_HIDDEN);
            view_update_osc_horizontal_settings(osc_horizontal_settings_obj);
            break;
        case OSC_TOOLBAR_TRIGGER:
            lv_obj_clear_flag(osc_trigger_settings_obj, LV_OBJ_FLAG_HIDDEN);
            view_update_osc_trigger_settings(osc_trigger_settings_obj);
            break;
        case OSC_TOOLBAR_CURSORS:
            lv_obj_clear_flag(osc_cursors_panel_obj, LV_OBJ_FLAG_HIDDEN);
            view_update_osc_cursors_panel(osc_cursors_panel_obj);
            lv_obj_remove_flag(cursor_line[CursorA][X], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(cursor_line[CursorB][X], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(cursor_line[CursorA][Y], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(cursor_line[CursorB][Y], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(cursor_label[CursorA][X], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(cursor_label[CursorB][X], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(cursor_label[CursorA][Y], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(cursor_label[CursorB][Y], LV_OBJ_FLAG_HIDDEN);
            osc_data_set_cursor_enabled(CursorA, true);
            osc_data_set_cursor_enabled(CursorB, true);
            break;
        default:
            break;
    }
}

UI_MODULE_REGISTER(osc_toolbar_panel) = {
    .name             = "osc_toolbar_panel",
    .init             = view_osc_toolbar_panel_init,
    .update           = view_update_osc_toolbar_panel,
    .event_init       = NULL,
    .update_period_ms = 100,
};
