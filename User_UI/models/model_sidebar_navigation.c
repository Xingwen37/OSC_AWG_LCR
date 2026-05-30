#include "model_sidebar_navigation.h"

// 当前选中的模块
static sidebar_module_t current_module = MODULE_OSCILLOSCOPE;

/**
 * 初始化导航栏模型
 */
void model_sidebar_navigation_init(void)
{
    current_module = MODULE_OSCILLOSCOPE;
}

/**
 * 获取当前选中的模块
 * @return 当前选中的模块类型
 */
sidebar_module_t model_sidebar_navigation_get_selected(void)
{
    return current_module;
}

/**
 * 设置选中的模块
 * @param module 要选中的模块类型
 */
void model_sidebar_navigation_set_selected(sidebar_module_t module)
{
    if (module >= 0 && module < MODULE_COUNT) {
        current_module = module;
    }
}