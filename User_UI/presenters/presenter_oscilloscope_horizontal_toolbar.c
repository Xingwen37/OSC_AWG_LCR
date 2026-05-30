#include "presenter_oscilloscope_horizontal_toolbar.h"
#include "../views/view_oscilloscope_horizontal_toolbar.h"
#include "../models/model_oscilloscope_horizontal_toolbar.h"

/**
 * 初始化水平设置presenter
 * @param parent 父容器
 */
void presenter_oscilloscope_horizontal_toolbar_init(lv_obj_t * parent)
{
    // 初始化model
    model_oscilloscope_horizontal_toolbar_init();

    // 创建view
    view_create_osc_toolbar_horizontal(parent);
}

/**
 * 更新水平设置presenter
 */
void presenter_oscilloscope_horizontal_toolbar_update(void)
{
    // 更新model
    model_oscilloscope_horizontal_toolbar_update();

    // 这里可以添加view更新逻辑
}
