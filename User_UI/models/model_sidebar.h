#ifndef MODEL_SIDEBAR_H
#define MODEL_SIDEBAR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl/lvgl.h"

// 定义导航栏可以切换的模块类型
typedef enum {
    UI_SIDEBAR_OSC = 0,
    UI_SIDEBAR_AWG,
    UI_SIDEBAR_LCR,
    UI_SIDEBAR_COUNT
} ui_sidebar_module_t;

// 初始化导航栏模型
extern void model_sidebar_init(void);

// 获取当前选中的模块
extern ui_sidebar_module_t model_sidebar_get_selected(void);

// 设置选中的模块
extern void model_sidebar_set_selected(ui_sidebar_module_t module);

#ifdef __cplusplus
}
#endif

#endif
