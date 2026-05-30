#ifndef VIEW_OSCILLOSCOPE_TOOLBAR_H
#define VIEW_OSCILLOSCOPE_TOOLBAR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"
#include "../models/model_oscilloscope_toolbar.h"

// 示波器二级工具栏组件
extern lv_obj_t * view_oscilloscope_toolbar;

// 各个设置界面容器
extern lv_obj_t * osc_toolbar_vertical;
extern lv_obj_t * osc_toolbar_horizontal;
extern lv_obj_t * osc_toolbar_trigger;
extern lv_obj_t * osc_toolbar_cursors;

// 初始化示波器二级工具栏视图
extern void view_oscilloscope_toolbar_init(lv_obj_t * screen);

// 更新示波器二级工具栏视图
extern void view_update_oscilloscope_toolbar(void);

// 设置工具栏的可见状态
extern void view_oscilloscope_toolbar_set_visible(bool visible);

// 切换到指定的设置界面
extern void view_oscilloscope_toolbar_switch_view(osc_toolbar_option_t option);

#ifdef __cplusplus
}
#endif

#endif
