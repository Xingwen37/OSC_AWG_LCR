#include "view_oscilloscope_toolbar.h"
#include "../common/ui_helpers.h"
#include "../models/model_oscilloscope_toolbar.h"
#include "view_oscilloscope_cursors_toolbar.h"
#include "view_oscilloscope_vertical_toolbar.h"
#include "view_oscilloscope_horizontal_toolbar.h"
#include "view_oscilloscope_trigger_toolbar.h"
#include "../views/view_oscilloscope_waveform.h"

// 示波器二级工具栏组件
lv_obj_t * view_oscilloscope_toolbar;
lv_obj_t * osc_toolbar_vertical;
lv_obj_t * osc_toolbar_horizontal;
lv_obj_t * osc_toolbar_trigger;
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
void view_oscilloscope_toolbar_init(lv_obj_t * screen)
{
    // 创建工具栏主容器
    view_oscilloscope_toolbar = lv_obj_create(screen);
    lv_obj_set_size(view_oscilloscope_toolbar, 150, 360);
    lv_obj_set_style_pad_left(view_oscilloscope_toolbar, 0,0);
    lv_obj_set_style_pad_right(view_oscilloscope_toolbar, 0,0);

    lv_obj_set_style_bg_color(view_oscilloscope_toolbar, lv_color_hex(UI_COLOR_BG_PANEL), 0);
    lv_obj_set_style_border_color(view_oscilloscope_toolbar, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_set_style_border_width(view_oscilloscope_toolbar, 1, 0);
    lv_obj_set_style_radius(view_oscilloscope_toolbar, 2, 0);
    // 定位在示波器导航栏的左侧
    lv_obj_align(view_oscilloscope_toolbar, LV_ALIGN_TOP_RIGHT, -30, 2);
    lv_obj_remove_flag(view_oscilloscope_toolbar, LV_OBJ_FLAG_SCROLLABLE);
    // 创建各个设置界面
    osc_toolbar_vertical = view_create_osc_toolbar_vertical(view_oscilloscope_toolbar);
    osc_toolbar_horizontal = view_create_osc_toolbar_horizontal(view_oscilloscope_toolbar);
    osc_toolbar_trigger = view_create_osc_toolbar_trigger(view_oscilloscope_toolbar);
    osc_toolbar_cursors = view_create_osc_toolbar_cursors(view_oscilloscope_toolbar);

    // 创建快捷功能按键
    osc_button_quick_actions[AUTO] = quick_action_button_create(view_oscilloscope_toolbar, AUTO, 140, 40, 0, 0, 0);
    osc_button_quick_actions[SINGLE] = quick_action_button_create(view_oscilloscope_toolbar, SINGLE, 68, 33, -35, 41 , 0);
    osc_button_quick_actions[RUN_STOP] = quick_action_button_create(view_oscilloscope_toolbar, RUN_STOP, 68, 33, 35, 41 , 10);
    osc_button_quick_actions[CLEAR] = quick_action_button_create(view_oscilloscope_toolbar, CLEAR, 68, 33, -35, 75,0);
    osc_button_quick_actions[DEFAULT] = quick_action_button_create(view_oscilloscope_toolbar, DEFAULT, 68, 33, 35, 75,0);

    // 默认隐藏
    view_oscilloscope_toolbar_set_visible(false);
}

/**
 * 更新示波器二级工具栏视图
 */
void view_update_oscilloscope_toolbar(void)
{
    // 获取当前选中的选项
    osc_toolbar_option_t selected = model_oscilloscope_toolbar_get_selected();

    // 切换到对应的设置界面
    view_oscilloscope_toolbar_switch_view(selected);

    // 更新可见状态
    bool visible = model_oscilloscope_toolbar_get_visible();
    view_oscilloscope_toolbar_set_visible(visible);
}

/**
 * 设置工具栏的可见状态
 * @param visible 是否可见
 */
void view_oscilloscope_toolbar_set_visible(bool visible)
{
    if (visible) {
        lv_obj_clear_flag(view_oscilloscope_toolbar, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(view_oscilloscope_toolbar, LV_OBJ_FLAG_HIDDEN);
    }
}

/**
 * 切换到指定的设置界面
 * @param option 要切换到的选项类型
 */
void view_oscilloscope_toolbar_switch_view(osc_toolbar_option_t option)
{
    // 隐藏所有设置界面
    lv_obj_add_flag(osc_toolbar_vertical, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_toolbar_horizontal, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_toolbar_trigger, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_toolbar_cursors, LV_OBJ_FLAG_HIDDEN);

    // 显示选中的设置界面
    switch (option) {
        case OSC_TOOLBAR_VERTICAL:
            lv_obj_clear_flag(osc_toolbar_vertical, LV_OBJ_FLAG_HIDDEN);
            view_update_oscilloscope_vertical_toolbar(osc_toolbar_vertical);
            break;
        case OSC_TOOLBAR_HORIZONTAL:
            lv_obj_clear_flag(osc_toolbar_horizontal, LV_OBJ_FLAG_HIDDEN);
            view_update_oscilloscope_horizontal_toolbar(osc_toolbar_horizontal);
            break;
        case OSC_TOOLBAR_TRIGGER:
            lv_obj_clear_flag(osc_toolbar_trigger, LV_OBJ_FLAG_HIDDEN);
            view_update_oscilloscope_trigger_toolbar(osc_toolbar_trigger);
            break;
        case OSC_TOOLBAR_CURSORS:
            lv_obj_clear_flag(osc_toolbar_cursors, LV_OBJ_FLAG_HIDDEN);
            view_update_oscilloscope_cursor_toolbar(osc_toolbar_cursors);
            lv_obj_remove_flag(cursor_line[CursorA][X], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(cursor_line[CursorB][X], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(cursor_line[CursorA][Y], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(cursor_line[CursorB][Y], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(cursor_label[CursorA][X], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(cursor_label[CursorB][X], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(cursor_label[CursorA][Y], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(cursor_label[CursorB][Y], LV_OBJ_FLAG_HIDDEN);
            osc_set_cursor_enabled(CursorA, true);
            osc_set_cursor_enabled(CursorB, true);
            break;
        default:
            break;
    }
}
