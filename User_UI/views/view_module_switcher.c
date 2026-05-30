#include "view_module_switcher.h"
#include "../common/ui_units.h"
#include "../models/model_module_switcher.h"
#include "presenters/presenter_module_switcher.h"
#include "core/ui_module.h"

// 导航栏组件
lv_obj_t * view_module_switcher;
lv_obj_t * module_switcher_buttons[MODULE_COUNT];

// 导航栏按钮的标签文本
static const char * module_switcher_labels[MODULE_COUNT] = {
    "OSC",
    "AWG",
    "DWM"
};

// 导航栏按钮的选中颜色
static uint32_t module_switcher_colors[MODULE_COUNT] = {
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
static lv_obj_t * view_create_module_switcher_button(lv_obj_t * parent, const char * label, int32_t y_pos, uint32_t color)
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
void view_module_switcher_init(lv_obj_t * screen)
{
    // 创建导航栏主容器
    view_module_switcher = lv_obj_create(screen);
    lv_obj_set_size(view_module_switcher, 30, 360);
    lv_obj_set_style_bg_color(view_module_switcher, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_set_style_border_color(view_module_switcher, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_set_style_border_width(view_module_switcher, 1, 0);
    lv_obj_set_style_radius(view_module_switcher, 2, 0);
    lv_obj_align(view_module_switcher, LV_ALIGN_TOP_RIGHT, -2, 5);
    lv_obj_remove_flag(view_module_switcher, LV_OBJ_FLAG_SCROLLABLE);

    // 创建导航按钮
    module_switcher_buttons[MODULE_OSCILLOSCOPE] = view_create_module_switcher_button(
        view_module_switcher,
        module_switcher_labels[MODULE_OSCILLOSCOPE],
        0,
        module_switcher_colors[MODULE_OSCILLOSCOPE]
    );

    module_switcher_buttons[MODULE_SIGNAL_GENERATOR] = view_create_module_switcher_button(
        view_module_switcher,
        module_switcher_labels[MODULE_SIGNAL_GENERATOR],
        118,
        module_switcher_colors[MODULE_SIGNAL_GENERATOR]
    );

    module_switcher_buttons[MODULE_MULTIMETER] = view_create_module_switcher_button(
        view_module_switcher,
        module_switcher_labels[MODULE_MULTIMETER],
        236,
        module_switcher_colors[MODULE_MULTIMETER]
    );

    // 设置初始选中状态
    view_module_switcher_set_selected(MODULE_OSCILLOSCOPE);
}

/**
 * 更新导航栏视图
 */
void view_update_module_switcher(void)
{
    // 获取当前选中的模块
    module_id_t selected = model_module_switcher_get_selected();

    // 更新选中状态
    view_module_switcher_set_selected(selected);
}

/**
 * 设置选中的导航按钮
 * @param module 要选中的模块类型
 */
void view_module_switcher_set_selected(module_id_t module)
{
    if (module < 0 || module >= MODULE_COUNT) return;

    // 更新所有按钮的样式
    for (int i = 0; i < MODULE_COUNT; i++) {
        if (i == module) {
            // 选中状态
            lv_obj_set_style_border_color(module_switcher_buttons[i], lv_color_hex(module_switcher_colors[i]), 0);
            lv_obj_set_style_bg_color(module_switcher_buttons[i], lv_color_hex(UI_COLOR_BG_PANEL), 0);
        } else {
            // 未选中状态
            lv_obj_set_style_border_color(module_switcher_buttons[i], lv_color_hex(UI_COLOR_BTN_DIM), 0);
            lv_obj_set_style_bg_color(module_switcher_buttons[i], lv_color_hex(UI_COLOR_BG_PANEL), 0);
        }
    }
}

static void module_switcher_init_cb(lv_obj_t *screen)
{
    model_module_switcher_init();
    view_module_switcher_init(screen);
}

UI_MODULE_REGISTER(module_switcher) = {
    .name             = "module_switcher",
    .init             = module_switcher_init_cb,
    .update           = view_update_module_switcher,
    .event_init       = event_init_module_switcher,
    .update_period_ms = 200,
};
