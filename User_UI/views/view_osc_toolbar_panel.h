#ifndef VIEW_OSCILLOSCOPE_TOOLBAR_H
#define VIEW_OSCILLOSCOPE_TOOLBAR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl/lvgl.h"
#include "../models/model_osc_toolbar_panel.h"

// 示波器二级工具栏组件
extern lv_obj_t * view_osc_toolbar_panel;

// 各个设置界面容器
extern lv_obj_t * osc_vertical_settings_obj;
extern lv_obj_t * osc_horizontal_settings_obj;
extern lv_obj_t * osc_trigger_settings_obj;
extern lv_obj_t * osc_cursors_panel_obj;

// 初始化示波器二级工具栏视图
extern void view_osc_toolbar_panel_init(lv_obj_t * screen);

// 更新示波器二级工具栏视图
extern void view_update_osc_toolbar_panel(void);

// 设置工具栏的可见状态
extern void view_osc_toolbar_panel_set_visible(bool visible);

// 切换到指定的设置界面
extern void view_osc_toolbar_panel_switch_view(osc_toolbar_option_t option);

#ifdef __cplusplus
}
#endif

#endif
