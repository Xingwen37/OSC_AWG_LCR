#ifndef VIEW_SIDEBAR_NAVIGATION_H
#define VIEW_SIDEBAR_NAVIGATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl/lvgl.h"
#include "../models/model_module_switcher.h"

// 导航栏主容器
extern lv_obj_t * view_module_switcher;

// 导航按钮数组
extern lv_obj_t * module_switcher_buttons[];

// 初始化导航栏视图
extern void view_module_switcher_init(lv_obj_t * screen);

// 更新导航栏视图
extern void view_update_module_switcher(void);

// 设置选中的导航按钮
extern void view_module_switcher_set_selected(module_id_t module);

#ifdef __cplusplus
}
#endif

#endif