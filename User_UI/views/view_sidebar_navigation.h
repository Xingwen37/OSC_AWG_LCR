#ifndef VIEW_SIDEBAR_NAVIGATION_H
#define VIEW_SIDEBAR_NAVIGATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"
#include "../models/model_sidebar_navigation.h"

// 导航栏主容器
extern lv_obj_t * view_sidebar_navigation;

// 导航按钮数组
extern lv_obj_t * sidebar_nav_buttons[];

// 初始化导航栏视图
extern void view_sidebar_navigation_init(lv_obj_t * screen);

// 更新导航栏视图
extern void view_update_sidebar_navigation(void);

// 设置选中的导航按钮
extern void view_sidebar_navigation_set_selected(sidebar_module_t module);

#ifdef __cplusplus
}
#endif

#endif