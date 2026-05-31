#ifndef VIEW_OSC_NAVIGATION_H
#define VIEW_OSC_NAVIGATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl/lvgl.h"
#include "../models/model_osc_toolbar.h"

// 示波器导航栏组件
extern lv_obj_t * view_osc_navigation_root;
extern lv_obj_t * view_osc_navigation_btns[OSC_TOOLBAR_COUNT];

// 初始化示波器导航栏视图
extern void view_osc_navigation_init(lv_obj_t * screen);

// 更新示波器导航栏视图
extern void view_osc_navigation_update(void);

// 设置选中的导航栏按钮
extern void view_osc_navigation_set_selected(osc_toolbar_t option);

// 设置导航栏的可见状态
extern void view_osc_navigation_set_visible(bool visible);

#ifdef __cplusplus
}
#endif

#endif
