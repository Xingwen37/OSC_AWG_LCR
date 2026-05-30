#include "model_oscilloscope_trigger_toolbar.h"

// 触发设置状态
static bool trigger_toolbar_visible = false;

/**
 * 初始化触发设置状态
 */
void model_oscilloscope_trigger_toolbar_init(void)
{
    trigger_toolbar_visible = false;
}

/**
 * 获取触发设置的可见状态
 * @return 是否可见
 */
bool model_oscilloscope_trigger_toolbar_get_visible(void)
{
    return trigger_toolbar_visible;
}

/**
 * 设置触发设置的可见状态
 * @param visible 是否可见
 */
void model_oscilloscope_trigger_toolbar_set_visible(bool visible)
{
    trigger_toolbar_visible = visible;
}

/**
 * 更新触发设置状态
 */
void model_oscilloscope_trigger_toolbar_update(void)
{
    // 这里可以添加状态更新逻辑
}
