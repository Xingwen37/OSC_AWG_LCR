#ifndef MODEL_SIDEBAR_NAVIGATION_H
#define MODEL_SIDEBAR_NAVIGATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"

// 定义导航栏可以切换的模块类型
typedef enum {
    MODULE_OSCILLOSCOPE = 0,
    MODULE_SIGNAL_GENERATOR,
    MODULE_MULTIMETER,
    MODULE_COUNT
} sidebar_module_t;

// 初始化导航栏模型
extern void model_sidebar_navigation_init(void);

// 获取当前选中的模块
extern sidebar_module_t model_sidebar_navigation_get_selected(void);

// 设置选中的模块
extern void model_sidebar_navigation_set_selected(sidebar_module_t module);

#ifdef __cplusplus
}
#endif

#endif