#include "model_oscilloscope_horizontal_toolbar.h"

// 水平设置状态
static bool horizontal_toolbar_visible = false;

/**
 * 初始化水平设置状态
 */
void model_oscilloscope_horizontal_toolbar_init(void)
{
    horizontal_toolbar_visible = false;
}

/**
 * 获取水平设置的可见状态
 * @return 是否可见
 */
bool model_oscilloscope_horizontal_toolbar_get_visible(void)
{
    return horizontal_toolbar_visible;
}

/**
 * 设置水平设置的可见状态
 * @param visible 是否可见
 */
void model_oscilloscope_horizontal_toolbar_set_visible(bool visible)
{
    horizontal_toolbar_visible = visible;
}

/**
 * 更新水平设置状态
 */
void model_oscilloscope_horizontal_toolbar_update(void)
{
    // 这里可以添加状态更新逻辑
}
