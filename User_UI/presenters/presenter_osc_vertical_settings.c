#include "presenter_osc_vertical_settings.h"
#include "../views/view_osc_vertical_settings.h"
#include "../models/model_osc_vertical_settings.h"

/**
 * 初始化垂直设置presenter
 * @param parent 父容器
 */
void presenter_osc_vertical_settings_init(lv_obj_t * parent)
{
    // 初始化model
    model_osc_vertical_settings_init();

    // 创建view
    view_create_osc_vertical_settings(parent);
}

/**
 * 更新垂直设置presenter
 */
void presenter_osc_vertical_settings_update(void)
{
    // 更新model
    model_osc_vertical_settings_update();

    // 这里可以添加view更新逻辑
}
