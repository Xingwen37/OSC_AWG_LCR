#include "model_oscilloscope_vertical_toolbar.h"

// 垂直设置状态
static bool vertical_toolbar_visible = false;

/**
 * 初始化垂直设置状态
 */
void model_oscilloscope_vertical_toolbar_init(void)
{
    vertical_toolbar_visible = false;
}

/**
 * 获取垂直设置的可见状态
 * @return 是否可见
 */
bool model_oscilloscope_vertical_toolbar_get_visible(void)
{
    return vertical_toolbar_visible;
}

/**
 * 设置垂直设置的可见状态
 * @param visible 是否可见
 */
void model_oscilloscope_vertical_toolbar_set_visible(bool visible)
{
    vertical_toolbar_visible = visible;
}

/**
 * 更新垂直设置状态
 */
void model_oscilloscope_vertical_toolbar_update(void)
{
    // 这里可以添加状态更新逻辑
}
