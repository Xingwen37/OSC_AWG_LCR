#include "view_osc_navigation.h"
#include "../common/ui_units.h"
#include "../models/model_osc_toolbar.h"

// 示波器导航栏组件
lv_obj_t * view_osc_navigation_root;
lv_obj_t * view_osc_navigation_btns[OSC_TOOLBAR_COUNT];

// 示波器导航栏按钮的标签文本
static const char * osc_nav_button_labels[OSC_TOOLBAR_COUNT] = {
    "V\nE\nR\nT",
    "H\nO\nR\nZ",
    "T\nR\nI\nG",
    "C\nU\nR\nS"
};

/**
 * 创建示波器导航栏按钮
 * @param parent 父容器
 * @param label 按钮文本
 * @param y_pos y轴位置
 * @return 创建的按钮对象
 */
static lv_obj_t * view_create_osc_nav_button(lv_obj_t * parent, const char * label, int32_t y_pos)
{
    lv_obj_t * btn = lv_btn_create(parent);
    lv_obj_set_size(btn, 30, 60);
    lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COLOR_BG_PANEL), 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(UI_COLOR_BTN_DIM), 0);
    lv_obj_set_style_border_width(btn, 2, 0);
    lv_obj_set_style_radius(btn, 2, 0);
    lv_obj_set_style_text_color(btn, lv_color_hex(UI_OSC_COLOR_CH1), 0);
    lv_obj_set_style_pad_all(btn, 5, 0);
    lv_obj_align(btn, LV_ALIGN_TOP_MID, 0, y_pos);
    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_OVERFLOW_VISIBLE);

    // 创建按钮标签
    lv_obj_t * btn_label = lv_label_create(btn);
    lv_label_set_text(btn_label, label);
    lv_obj_set_size(btn_label, 24, 54);
    lv_label_set_long_mode(btn_label, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(btn_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(btn_label, 0, 0);
    lv_obj_center(btn_label);

    return btn;
}

/**
 * 初始化示波器导航栏视图
 * @param screen 父屏幕对象
 */
void view_osc_navigation_init(lv_obj_t * screen)
{
    // 创建示波器导航栏主容器
    view_osc_navigation_root = lv_obj_create(screen);
    lv_obj_set_size(view_osc_navigation_root, 30, 246);
    lv_obj_set_style_bg_color(view_osc_navigation_root, lv_color_hex(UI_COLOR_BG_PANEL), 0);
    lv_obj_set_style_border_color(view_osc_navigation_root, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_set_style_border_width(view_osc_navigation_root, 1, 0);
    lv_obj_set_style_radius(view_osc_navigation_root, 2, 0);
    // 定位在右侧导航栏的左侧
    lv_obj_align(view_osc_navigation_root, LV_ALIGN_TOP_RIGHT, -180, 2);
    lv_obj_remove_flag(view_osc_navigation_root, LV_OBJ_FLAG_SCROLLABLE);

    // 创建导航按钮
    for (int i = 0; i < OSC_TOOLBAR_COUNT; i++) {
        view_osc_navigation_btns[i] = view_create_osc_nav_button(
            view_osc_navigation_root,
            osc_nav_button_labels[i],
            i * 60 - 20
        );
    }

    // 设置初始选中状态
    view_osc_navigation_set_selected(OSC_TOOLBAR_VERTICAL);

    // 默认隐藏
    view_osc_navigation_set_visible(false);
}

/**
 * 更新示波器导航栏视图
 *
 * 加 selected guard:set_selected 内部对 4 个按钮 set_style_border_color +
 * set_style_text_color,LVGL 9 即使颜色没变也会 invalidate.加 guard 后只在
 * selected 真变化时才重设按钮样式. visible 已有原 guard,保留.
 */
void view_osc_navigation_update(void)
{
    static osc_toolbar_t s_last_selected = (osc_toolbar_t)-1;
    static bool          s_first_run     = true;

    // 获取当前选中的选项
    osc_toolbar_t selected = model_osc_toolbar_get_selected();
    if (s_first_run || selected != s_last_selected) {
        s_first_run     = false;
        s_last_selected = selected;
        view_osc_navigation_set_selected(selected);
    }

    // 更新可见状态
    static bool last_visible = false;
    bool visible = model_osc_toolbar_get_visible();
    if (visible != last_visible) {
        view_osc_navigation_set_visible(visible);
        last_visible = visible;
    }
}

/**
 * 设置选中的导航栏按钮
 * @param option 要选中的选项类型
 */
void view_osc_navigation_set_selected(osc_toolbar_t option)
{
    if (option < 0 || option >= OSC_TOOLBAR_COUNT) return;

    // 更新所有按钮的样式
    for (int i = 0; i < OSC_TOOLBAR_COUNT; i++) {
        if (i == option) {
            // 选中状态
            lv_obj_set_style_border_color(view_osc_navigation_btns[i], lv_color_hex(osc_selected_channel_color_get()), 0);
            lv_obj_set_style_text_color(view_osc_navigation_btns[i], lv_color_hex(osc_selected_channel_color_get()), 0);
        } else {
            // 未选中状态
            lv_obj_set_style_border_color(view_osc_navigation_btns[i], lv_color_hex(UI_COLOR_BTN_DIM), 0);
            lv_obj_set_style_text_color(view_osc_navigation_btns[i], lv_color_hex(osc_selected_channel_color_dim_get()), 0);
        }
    }
}

/**
 * 设置导航栏的可见状态
 * @param visible 是否可见
 */
void view_osc_navigation_set_visible(bool visible)
{
    if (visible) {
        lv_obj_clear_flag(view_osc_navigation_root, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(view_osc_navigation_root, LV_OBJ_FLAG_HIDDEN);
    }
}
