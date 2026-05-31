#include "view_sidebar.h"
#include "../common/ui_units.h"
#include "../models/model_sidebar.h"
#include "core/ui_module.h"

extern void event_init_sidebar(void);

// 导航栏组件
lv_obj_t * view_sidebar_navigation_root;
lv_obj_t * view_sidebar_navigation_btns[UI_SIDEBAR_COUNT];

// 导航栏按钮的标签文本
static const char * sidebar_button_labels[UI_SIDEBAR_COUNT] = {
    "OSC",
    "AWG",
    "DWM"
};

// 导航栏按钮的选中颜色
static uint32_t sidebar_button_colors[UI_SIDEBAR_COUNT] = {
    UI_OSC_COLOR_CH1,
    UI_AWG_COLOR_CH1,
    UI_DWM_COLOR_CH1
};

/**
 * 创建导航栏按钮
 * @param parent 父容器
 * @param label 按钮文本
 * @param y_pos y轴位置
 * @param color 按钮颜色
 * @return 创建的按钮对象
 */
static lv_obj_t * view_create_sidebar_button(lv_obj_t * parent, const char * label, int32_t y_pos, uint32_t color)
{
    lv_obj_t * btn = lv_btn_create(parent);
    lv_obj_set_size(btn, 25, 118);
    lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COLOR_BG_PANEL), 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(UI_COLOR_BTN_DIM), 0);
    lv_obj_set_style_border_width(btn, 2, 0);
    lv_obj_set_style_radius(btn, 1, 0);
    lv_obj_set_style_text_color(btn, lv_color_hex(color), 0);
    lv_obj_set_style_pad_all(btn, 10, 0);
    lv_obj_align(btn, LV_ALIGN_TOP_MID, 0, y_pos - 20);
    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

    // 创建按钮标签
    lv_obj_t * btn_label = lv_label_create(btn);
    lv_label_set_text(btn_label, label);
    lv_label_set_text(btn_label, label);
    lv_obj_set_style_transform_rotation(btn_label, 900, 0);
    lv_obj_align(btn_label, LV_ALIGN_LEFT_MID, 7, -10);
    //lv_obj_center(btn_label);

    return btn;
}

/**
 * 初始化导航栏视图
 * @param screen 父屏幕对象
 */
void view_sidebar_init(lv_obj_t * screen)
{
    // 创建导航栏主容器
    view_sidebar_navigation_root = lv_obj_create(screen);
    lv_obj_set_size(view_sidebar_navigation_root, 30, 360);
    lv_obj_set_style_bg_color(view_sidebar_navigation_root, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_set_style_border_color(view_sidebar_navigation_root, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_set_style_border_width(view_sidebar_navigation_root, 1, 0);
    lv_obj_set_style_radius(view_sidebar_navigation_root, 2, 0);
    lv_obj_align(view_sidebar_navigation_root, LV_ALIGN_TOP_RIGHT, -2, 5);
    lv_obj_remove_flag(view_sidebar_navigation_root, LV_OBJ_FLAG_SCROLLABLE);

    // 创建导航按钮
    view_sidebar_navigation_btns[UI_SIDEBAR_OSC] = view_create_sidebar_button(
        view_sidebar_navigation_root,
        sidebar_button_labels[UI_SIDEBAR_OSC],
        0,
        sidebar_button_colors[UI_SIDEBAR_OSC]
    );

    view_sidebar_navigation_btns[UI_SIDEBAR_AWG] = view_create_sidebar_button(
        view_sidebar_navigation_root,
        sidebar_button_labels[UI_SIDEBAR_AWG],
        118,
        sidebar_button_colors[UI_SIDEBAR_AWG]
    );

    view_sidebar_navigation_btns[UI_SIDEBAR_DWM] = view_create_sidebar_button(
        view_sidebar_navigation_root,
        sidebar_button_labels[UI_SIDEBAR_DWM],
        236,
        sidebar_button_colors[UI_SIDEBAR_DWM]
    );

    // 设置初始选中状态
    view_sidebar_set_selected(UI_SIDEBAR_OSC);
}

/**
 * 更新导航栏视图
 */
void view_sidebar_update(void)
{
    // 获取当前选中的模块
    ui_sidebar_module_t selected = model_sidebar_get_selected();

    // 更新选中状态
    view_sidebar_set_selected(selected);
}

/**
 * 设置选中的导航按钮
 * @param module 要选中的模块类型
 */
void view_sidebar_set_selected(ui_sidebar_module_t module)
{
    if (module < 0 || module >= UI_SIDEBAR_COUNT) return;

    // 更新所有按钮的样式
    for (int i = 0; i < UI_SIDEBAR_COUNT; i++) {
        if (i == module) {
            // 选中状态
            lv_obj_set_style_border_color(view_sidebar_navigation_btns[i], lv_color_hex(sidebar_button_colors[i]), 0);
            lv_obj_set_style_bg_color(view_sidebar_navigation_btns[i], lv_color_hex(UI_COLOR_BG_PANEL), 0);
        } else {
            // 未选中状态
            lv_obj_set_style_border_color(view_sidebar_navigation_btns[i], lv_color_hex(UI_COLOR_BTN_DIM), 0);
            lv_obj_set_style_bg_color(view_sidebar_navigation_btns[i], lv_color_hex(UI_COLOR_BG_PANEL), 0);
        }
    }
}

/* ---------- ui_kernel 模块注册（事件驱动，无周期 update） ---------- */
static void sidebar_init_cb(lv_obj_t *screen)
{
    model_sidebar_init();
    view_sidebar_init(screen);
}

UI_MODULE_REGISTER(sidebar) = {
    .name = "sidebar",
    .init = sidebar_init_cb,
    .update = NULL,
    .event_init = event_init_sidebar,
    .update_period_ms = 0,
};
