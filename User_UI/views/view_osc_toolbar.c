#include "view_osc_toolbar.h"
#include "../common/ui_units.h"
#include "../models/model_osc_toolbar.h"
#include "view_osc_cursor_toolbar.h"
#include "view_osc_vertical_toolbar.h"
#include "view_osc_horizontal_toolbar.h"
#include "view_osc_trigger_toolbar.h"
#include "view_osc_navigation.h"
#include "../views/view_osc_wave_display.h"
#include "core/ui_module.h"
#include "data/osc_data.h"

extern void event_init_osc_navigation(void);
extern void event_init_osc_cursor_toolbar_setting_btn(void);

// 示波器二级工具栏组件
lv_obj_t * view_osc_toolbar;
lv_obj_t * osc_toolbar_vertical;
lv_obj_t * osc_toolbar_horizontal;
lv_obj_t * osc_toolbar_trigger;
lv_obj_t * osc_button_quick_actions[OSC_QUICK_COUNT];

const char * quick_action_labels[OSC_QUICK_COUNT] = {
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
    if(quick_action == OSC_QUICK_AUTO)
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
void view_osc_toolbar_init(lv_obj_t * screen)
{
    // 创建工具栏主容器
    view_osc_toolbar = lv_obj_create(screen);
    lv_obj_set_size(view_osc_toolbar, 150, 360);
    lv_obj_set_style_pad_left(view_osc_toolbar, 0,0);
    lv_obj_set_style_pad_right(view_osc_toolbar, 0,0);

    lv_obj_set_style_bg_color(view_osc_toolbar, lv_color_hex(UI_COLOR_BG_PANEL), 0);
    lv_obj_set_style_border_color(view_osc_toolbar, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_set_style_border_width(view_osc_toolbar, 1, 0);
    lv_obj_set_style_radius(view_osc_toolbar, 2, 0);
    // 定位在示波器导航栏的左侧
    lv_obj_align(view_osc_toolbar, LV_ALIGN_TOP_RIGHT, -30, 2);
    lv_obj_remove_flag(view_osc_toolbar, LV_OBJ_FLAG_SCROLLABLE);
    // 创建各个设置界面
    osc_toolbar_vertical = view_create_osc_toolbar_vertical(view_osc_toolbar);
    osc_toolbar_horizontal = view_create_osc_toolbar_horizontal(view_osc_toolbar);
    osc_toolbar_trigger = view_create_osc_toolbar_trigger(view_osc_toolbar);
    osc_toolbar_cursors = view_create_osc_toolbar_cursors(view_osc_toolbar);

    // 创建快捷功能按键
    osc_button_quick_actions[OSC_QUICK_AUTO] = quick_action_button_create(view_osc_toolbar, OSC_QUICK_AUTO, 140, 40, 0, 0, 0);
    osc_button_quick_actions[OSC_QUICK_SINGLE] = quick_action_button_create(view_osc_toolbar, OSC_QUICK_SINGLE, 68, 33, -35, 41 , 0);
    osc_button_quick_actions[OSC_QUICK_RUN_STOP] = quick_action_button_create(view_osc_toolbar, OSC_QUICK_RUN_STOP, 68, 33, 35, 41 , 10);
    osc_button_quick_actions[OSC_QUICK_CLEAR] = quick_action_button_create(view_osc_toolbar, OSC_QUICK_CLEAR, 68, 33, -35, 75,0);
    osc_button_quick_actions[OSC_QUICK_DEFAULT] = quick_action_button_create(view_osc_toolbar, OSC_QUICK_DEFAULT, 68, 33, 35, 75,0);

    // 默认隐藏
    view_osc_toolbar_set_visible(false);
}

/**
 * 更新示波器二级工具栏视图
 *
 * 加 selected/visible guard:之前每 100 ms 无条件调 switch_view + set_visible,
 * LVGL 9 的 lv_obj_add_flag(LV_OBJ_FLAG_HIDDEN) 即使 flag 已是 HIDDEN 也会
 * 让父对象 invalidate;view_create_osc_toolbar_*_update 也会刷新所有子 widget,
 * 导致 4 个子 toolbar 持续被 LVGL 重画.加 guard 后只在状态真变化时才 switch.
 */
void view_osc_toolbar_update(void)
{
    static osc_toolbar_t s_last_selected = (osc_toolbar_t)-1;
    static bool          s_last_visible  = false;
    static bool          s_first_run     = true;

    osc_toolbar_t selected = model_osc_toolbar_get_selected();
    bool          visible  = model_osc_toolbar_get_visible();

    if (!s_first_run && selected == s_last_selected && visible == s_last_visible) return;
    s_first_run     = false;
    s_last_selected = selected;
    s_last_visible  = visible;

    /* 切换到对应的设置界面 */
    view_osc_toolbar_switch_view(selected);

    /* 更新可见状态 */
    view_osc_toolbar_set_visible(visible);
}

/**
 * 设置工具栏的可见状态
 * @param visible 是否可见
 */
void view_osc_toolbar_set_visible(bool visible)
{
    if (visible) {
        lv_obj_clear_flag(view_osc_toolbar, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(view_osc_toolbar, LV_OBJ_FLAG_HIDDEN);
    }
}

/**
 * 切换到指定的设置界面
 * @param option 要切换到的选项类型
 */
void view_osc_toolbar_switch_view(osc_toolbar_t option)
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
            view_osc_vertical_toolbar_update(osc_toolbar_vertical);
            break;
        case OSC_TOOLBAR_HORIZONTAL:
            lv_obj_clear_flag(osc_toolbar_horizontal, LV_OBJ_FLAG_HIDDEN);
            view_osc_horizontal_toolbar_update(osc_toolbar_horizontal);
            break;
        case OSC_TOOLBAR_TRIGGER:
            lv_obj_clear_flag(osc_toolbar_trigger, LV_OBJ_FLAG_HIDDEN);
            view_osc_trigger_toolbar_update(osc_toolbar_trigger);
            break;
        case OSC_TOOLBAR_CURSORS:
            lv_obj_clear_flag(osc_toolbar_cursors, LV_OBJ_FLAG_HIDDEN);
            view_osc_cursor_toolbar_update(osc_toolbar_cursors);
            lv_obj_remove_flag(osc_cursor_line[OSC_CURSOR_A][OSC_AXIS_X], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(osc_cursor_line[OSC_CURSOR_B][OSC_AXIS_X], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(osc_cursor_line[OSC_CURSOR_A][OSC_AXIS_Y], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(osc_cursor_line[OSC_CURSOR_B][OSC_AXIS_Y], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(osc_cursor_label[OSC_CURSOR_A][OSC_AXIS_X], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(osc_cursor_label[OSC_CURSOR_B][OSC_AXIS_X], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(osc_cursor_label[OSC_CURSOR_A][OSC_AXIS_Y], LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(osc_cursor_label[OSC_CURSOR_B][OSC_AXIS_Y], LV_OBJ_FLAG_HIDDEN);
            osc_data_set_cursor_enabled(OSC_CURSOR_A, true);
            osc_data_set_cursor_enabled(OSC_CURSOR_B, true);
            break;
        default:
            break;
    }
}

/* ---------- ui_kernel 模块注册 ----------
 * 工具栏与导航栏共用一个模块槽位：toolbar init 依赖 waveform init 已建好
 * osc_cursor_line[]/osc_cursor_label[]，所以放在波形模块之后；这里通过 init_cb 同时
 * 创建 toolbar + 导航栏。update_cb 同时跑 cursor 模型派生（dX/dY/freq）+
 * 三个视图刷新。事件初始化挂导航按钮 + 光标 AX/AY 切换按钮。 */
extern void model_osc_cursor_toolbar_update(void);

static void osc_toolbar_init_cb(lv_obj_t *screen)
{
    osc_data_init_once();
    model_osc_toolbar_init();
    view_osc_toolbar_init(screen);
    view_osc_navigation_init(screen);
}

static void osc_toolbar_update_cb(void)
{
    model_osc_cursor_toolbar_update();
    view_osc_toolbar_update();
    view_osc_navigation_update();
}

static void osc_toolbar_event_init_cb(void)
{
    event_init_osc_navigation();
    event_init_osc_cursor_toolbar_setting_btn();
}

UI_MODULE_REGISTER(osc_toolbar) = {
    .name = "osc_toolbar",
    .init = osc_toolbar_init_cb,
    .update = osc_toolbar_update_cb,
    .event_init = osc_toolbar_event_init_cb,
    .update_period_ms = 100,
};
