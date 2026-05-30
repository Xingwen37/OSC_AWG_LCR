#include "presenter_osc_horizontal_settings.h"
#include "../views/view_osc_horizontal_settings.h"
#include "../models/model_osc_horizontal_settings.h"

/**
 * 初始化水平设置presenter
 * @param parent 父容器
 */
void presenter_osc_horizontal_settings_init(lv_obj_t * parent)
{
    // 初始化model
    model_osc_horizontal_settings_init();

    // 创建view
    view_create_osc_horizontal_settings(parent);
}

/**
 * 更新水平设置presenter
 */
void presenter_osc_horizontal_settings_update(void)
{
    // 更新model
    model_osc_horizontal_settings_update();

    // 这里可以添加view更新逻辑
}
