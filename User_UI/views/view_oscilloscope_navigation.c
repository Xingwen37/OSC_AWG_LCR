#include "view_oscilloscope_navigation.h"
#include "../common/ui_helpers.h"
#include "../models/model_oscilloscope_toolbar.h"

// 示波器导航栏组件
lv_obj_t * view_oscilloscope_navigation;
lv_obj_t * osc_nav_buttons[OSC_TOOLBAR_COUNT];

// 示波器导航栏按钮的标签文本
static const char * osc_nav_button_labels[OSC_TOOLBAR_COUNT] = {
    "Vertical",
    "Horizontal",
    "Trigger",
    "Cursors"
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

    // 创建按钮标签
    lv_obj_t * btn_label = lv_label_create(btn);
    lv_label_set_text(btn_label, label);
    lv_obj_center(btn_label);
    lv_obj_set_style_transform_rotation(btn_label, 900, 0);
    lv_obj_align(btn_label, LV_ALIGN_LEFT_MID, 15, -20);

    return btn;
}

/**
 * 初始化示波器导航栏视图
 * @param screen 父屏幕对象
 */
void view_oscilloscope_navigation_init(lv_obj_t * screen)
{
    // 创建示波器导航栏主容器
    view_oscilloscope_navigation = lv_obj_create(screen);
    lv_obj_set_size(view_oscilloscope_navigation, 30, 246);
    lv_obj_set_style_bg_color(view_oscilloscope_navigation, lv_color_hex(UI_COLOR_BG_PANEL), 0);
    lv_obj_set_style_border_color(view_oscilloscope_navigation, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_set_style_border_width(view_oscilloscope_navigation, 1, 0);
    lv_obj_set_style_radius(view_oscilloscope_navigation, 2, 0);
    // 定位在右侧导航栏的左侧
    lv_obj_align(view_oscilloscope_navigation, LV_ALIGN_TOP_RIGHT, -180, 2);
    lv_obj_remove_flag(view_oscilloscope_navigation, LV_OBJ_FLAG_SCROLLABLE);

    // 创建导航按钮
    for (int i = 0; i < OSC_TOOLBAR_COUNT; i++) {
        osc_nav_buttons[i] = view_create_osc_nav_button(
            view_oscilloscope_navigation,
            osc_nav_button_labels[i],
            i * 60 - 20
        );
    }

    // 设置初始选中状态
    view_oscilloscope_navigation_set_selected(OSC_TOOLBAR_VERTICAL);

    // 默认隐藏
    view_oscilloscope_navigation_set_visible(false);
}

/**
 * 更新示波器导航栏视图
 */
void view_update_oscilloscope_navigation(void)
{

    // 获取当前选中的选项
    osc_toolbar_option_t selected = model_oscilloscope_toolbar_get_selected();

    view_oscilloscope_navigation_set_selected(selected);


    // 更新可见状态
    static bool last_visible = false;
    bool visible = model_oscilloscope_toolbar_get_visible();
    if (visible != last_visible) {
        view_oscilloscope_navigation_set_visible(visible);
        last_visible = visible;
    }
}

/**
 * 设置选中的导航栏按钮
 * @param option 要选中的选项类型
 */
void view_oscilloscope_navigation_set_selected(osc_toolbar_option_t option)
{
    if (option < 0 || option >= OSC_TOOLBAR_COUNT) return;

    // 更新所有按钮的样式
    for (int i = 0; i < OSC_TOOLBAR_COUNT; i++) {
        if (i == option) {
            // 选中状态
            lv_obj_set_style_border_color(osc_nav_buttons[i], lv_color_hex(osc_get_selected_channel_color()), 0);
            lv_obj_set_style_text_color(osc_nav_buttons[i], lv_color_hex(osc_get_selected_channel_color()), 0);
        } else {
            // 未选中状态
            lv_obj_set_style_border_color(osc_nav_buttons[i], lv_color_hex(UI_COLOR_BTN_DIM), 0);
            lv_obj_set_style_text_color(osc_nav_buttons[i], lv_color_hex(osc_get_selected_channel_color_dim()), 0);
        }
    }
}

/**
 * 设置导航栏的可见状态
 * @param visible 是否可见
 */
void view_oscilloscope_navigation_set_visible(bool visible)
{
    if (visible) {
        lv_obj_clear_flag(view_oscilloscope_navigation, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(view_oscilloscope_navigation, LV_OBJ_FLAG_HIDDEN);
    }
}
