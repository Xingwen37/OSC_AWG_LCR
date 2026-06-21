#include "view_osc_toolbar.h"
#include "../common/ui_units.h"
#include "../models/model_osc_toolbar.h"
#include "view_osc_cursor_toolbar.h"
#include "view_osc_vertical_toolbar.h"
#include "view_osc_horizontal_toolbar.h"
#include "view_osc_trigger_toolbar.h"
#include "view_osc_navigation.h"
#include "../views/view_osc_wave_display.h"
#include "../presenters/presenter_osc_vertical_toolbar.h"
#include "../presenters/presenter_osc_horizontal_toolbar.h"
#include "../presenters/presenter_osc_trigger_toolbar.h"
#include "core/ui_module.h"
#include "data/osc_data.h"

extern void event_init_osc_navigation(void);
extern void event_init_osc_cursor_toolbar_setting_btn(void);

// 示波器二级工具栏组件
lv_obj_t * view_osc_toolbar;
lv_obj_t * osc_toolbar_vertical;
lv_obj_t * osc_toolbar_horizontal;
lv_obj_t * osc_toolbar_trigger;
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
    static uint32_t      s_last_wave_v   = 0;
    static uint32_t      s_last_sel_v    = 0;
    static uint32_t      s_last_tool_v   = 0;
    static uint32_t      s_last_cursor_v = 0;
    static bool          s_first_run     = true;

    osc_toolbar_t selected = model_osc_toolbar_get_selected();
    bool          visible  = model_osc_toolbar_get_visible();
    uint32_t wave_v = osc_data_get_group_version(OSC_GROUP_WAVE_PARAM);
    uint32_t sel_v  = osc_data_get_group_version(OSC_GROUP_SELECTION);
    uint32_t tool_v = osc_data_get_group_version(OSC_GROUP_TOOLBAR);
    uint32_t cursor_v = osc_data_get_group_version(OSC_GROUP_CURSOR);

    bool layout_changed = s_first_run || selected != s_last_selected || visible != s_last_visible;
    bool content_changed = s_first_run || wave_v != s_last_wave_v ||
                           sel_v != s_last_sel_v || tool_v != s_last_tool_v;
    bool cursor_changed = s_first_run || cursor_v != s_last_cursor_v;

    if (!layout_changed && !content_changed && !cursor_changed) {
        return;
    }
    s_first_run     = false;
    s_last_selected = selected;
    s_last_visible  = visible;
    s_last_wave_v   = wave_v;
    s_last_sel_v    = sel_v;
    s_last_tool_v   = tool_v;
    s_last_cursor_v = cursor_v;

    /* 切换到对应的设置界面 */
    if (layout_changed || content_changed) {
        view_osc_toolbar_switch_view(selected);

    /* 更新可见状态 */
        view_osc_toolbar_set_visible(visible);
    } else if (cursor_changed && visible && selected == OSC_TOOLBAR_CURSORS) {
        view_osc_cursor_toolbar_update();
    }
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
            view_osc_cursor_toolbar_update();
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
    event_init_osc_vertical_toolbar();
    event_init_osc_horizontal_toolbar();
    event_init_osc_trigger_toolbar();
    event_init_osc_cursor_toolbar_setting_btn();
}

UI_MODULE_REGISTER(osc_toolbar) = {
    .name = "osc_toolbar",
    .init = osc_toolbar_init_cb,
    .update = osc_toolbar_update_cb,
    .event_init = osc_toolbar_event_init_cb,
    .update_period_ms = 33,
};
