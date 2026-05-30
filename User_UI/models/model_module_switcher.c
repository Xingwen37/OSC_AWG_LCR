#include "model_module_switcher.h"

// 当前选中的模块
static module_id_t current_module = MODULE_OSCILLOSCOPE;

/**
 * 初始化导航栏模型
 */
void model_module_switcher_init(void)
{
    current_module = MODULE_OSCILLOSCOPE;
}

/**
 * 获取当前选中的模块
 * @return 当前选中的模块类型
 */
module_id_t model_module_switcher_get_selected(void)
{
    return current_module;
}

/**
 * 设置选中的模块
 * @param module 要选中的模块类型
 */
void model_module_switcher_set_selected(module_id_t module)
{
    if (module >= 0 && module < MODULE_COUNT) {
        current_module = module;
    }
}