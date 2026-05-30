#ifndef VIEW_OSCILLOSCOPE_NAVIGATION_H
#define VIEW_OSCILLOSCOPE_NAVIGATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"
#include "../models/model_oscilloscope_toolbar.h"

// 示波器导航栏组件
extern lv_obj_t * view_oscilloscope_navigation;
extern lv_obj_t * osc_nav_buttons[OSC_TOOLBAR_COUNT];

// 初始化示波器导航栏视图
extern void view_oscilloscope_navigation_init(lv_obj_t * screen);

// 更新示波器导航栏视图
extern void view_update_oscilloscope_navigation(void);

// 设置选中的导航栏按钮
extern void view_oscilloscope_navigation_set_selected(osc_toolbar_option_t option);

// 设置导航栏的可见状态
extern void view_oscilloscope_navigation_set_visible(bool visible);

#ifdef __cplusplus
}
#endif

#endif
