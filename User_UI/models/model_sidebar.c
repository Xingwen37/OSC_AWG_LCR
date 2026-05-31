#include "model_sidebar.h"

// 当前选中的模块
static ui_sidebar_module_t current_module = UI_SIDEBAR_OSC;

/**
 * 初始化导航栏模型
 */
void model_sidebar_init(void)
{
    current_module = UI_SIDEBAR_OSC;
}

/**
 * 获取当前选中的模块
 * @return 当前选中的模块类型
 */
ui_sidebar_module_t model_sidebar_get_selected(void)
{
    return current_module;
}

/**
 * 设置选中的模块
 * @param module 要选中的模块类型
 */
void model_sidebar_set_selected(ui_sidebar_module_t module)
{
    if (module >= 0 && module < UI_SIDEBAR_COUNT) {
        current_module = module;
    }
}