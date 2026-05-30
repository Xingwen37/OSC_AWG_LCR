#ifndef MODEL_SIDEBAR_NAVIGATION_H
#define MODEL_SIDEBAR_NAVIGATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

// 定义导航栏可以切换的模块类型
typedef enum {
    MODULE_OSCILLOSCOPE = 0,
    MODULE_SIGNAL_GENERATOR,
    MODULE_MULTIMETER,
    MODULE_COUNT
} module_id_t;

// 初始化导航栏模型
extern void model_module_switcher_init(void);

// 获取当前选中的模块
extern module_id_t model_module_switcher_get_selected(void);

// 设置选中的模块
extern void model_module_switcher_set_selected(module_id_t module);

#ifdef __cplusplus
}
#endif

#endif