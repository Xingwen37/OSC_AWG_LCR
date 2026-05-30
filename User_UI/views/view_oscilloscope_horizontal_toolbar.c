#include "view_oscilloscope_horizontal_toolbar.h"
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
 * 创建标签和下拉框组合
 * @param container 父容器
 * @param label_text 标签文本
 * @param dropdown_options 下拉框选项
 * @param y_pos Y轴位置
 * @param dropdown_width 下拉框宽度
 * @return 创建的下拉框对象
 */
static lv_obj_t * create_label_dropdown_pair(lv_obj_t * container, const char * label_text, const char * dropdown_options, int y_pos, int dropdown_width)
{
    // 创建标签
    lv_obj_t * label = lv_label_create(container);
    lv_label_set_text(label, label_text);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(label, LV_ALIGN_TOP_LEFT, -20, y_pos);

    // 创建下拉框
    lv_obj_t * dropdown = lv_dropdown_create(container);
    lv_dropdown_set_options(dropdown, dropdown_options);
    lv_obj_set_size(dropdown, dropdown_width, 30);
    lv_obj_align(dropdown, LV_ALIGN_TOP_LEFT, -20, y_pos + 30);

    return dropdown;
}

/**
 * 创建水平设置界面
 * @param parent 父容器
 * @return 创建的水平设置界面容器
 */
lv_obj_t * view_create_osc_toolbar_horizontal(lv_obj_t * parent)
{
    lv_obj_t * container = create_settings_container(parent);

    // 添加时间基准设置
    create_label_dropdown_pair(container, "Time Base:", "1ms/div\n500us/div\n200us/div\n100us/div\n50us/div", 10, 120);

    // 添加采样率设置
    create_label_dropdown_pair(container, "Sample Rate:", "100MSa/s\n50MSa/s\n20MSa/s\n10MSa/s", 80, 120);

    return container;
}

/**
 * 更新水平工具栏视图
 * @param container 工具栏容器
 */
void view_update_oscilloscope_horizontal_toolbar(lv_obj_t * container)
{
    // 预留水平工具栏更新逻辑（如时间基准、采样率刷新）
}
