#ifndef VIEW_SIDEBAR_H
#define VIEW_SIDEBAR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl/lvgl.h"
#include "../models/model_sidebar.h"

// 导航栏主容器
extern lv_obj_t * view_sidebar_navigation_root;

// 导航按钮数组
extern lv_obj_t * view_sidebar_navigation_btns[];

// 初始化导航栏视图
extern void view_sidebar_init(lv_obj_t * screen);

// 更新导航栏视图
extern void view_sidebar_update(void);

// 设置选中的导航按钮
extern void view_sidebar_set_selected(ui_sidebar_module_t module);

#ifdef __cplusplus
}
#endif

#endif