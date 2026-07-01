#ifndef VIEW_OSC_TOOLBAR_H
#define VIEW_OSC_TOOLBAR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl/lvgl.h"
#include "../models/model_osc_toolbar.h"
#include "../presenters/presenter_osc_numeric_input.h"

// 示波器二级工具栏组件
extern lv_obj_t * view_osc_toolbar;

// 各个设置界面容器
extern lv_obj_t * osc_toolbar_vertical;
extern lv_obj_t * osc_toolbar_horizontal;
extern lv_obj_t * osc_toolbar_trigger;
extern lv_obj_t * osc_toolbar_cursors;
extern lv_obj_t *osc_numeric_digit_btns[10];
extern lv_obj_t *osc_numeric_sign_btn;
extern lv_obj_t *osc_numeric_decimal_btn;
extern lv_obj_t *osc_numeric_unit_dropdown;
extern lv_obj_t *osc_numeric_delete_btn;
extern lv_obj_t *osc_numeric_cancel_btn;
extern lv_obj_t *osc_numeric_enter_btn;

// 初始化示波器二级工具栏视图
extern void view_osc_toolbar_init(lv_obj_t * screen);

// 更新示波器二级工具栏视图
extern void view_osc_toolbar_update(void);

// 设置工具栏的可见状态
extern void view_osc_toolbar_set_visible(bool visible);

// 切换到指定的设置界面
extern void view_osc_toolbar_switch_view(osc_toolbar_t option);
void view_osc_toolbar_numeric_open(osc_numeric_input_target_t target,
                                   ui_channel_t channel, bool time_units,
                                   const char *value, const char *unit);
void view_osc_toolbar_numeric_set_value(const char *value, const char *unit,
                                        const char *status);
void view_osc_toolbar_numeric_close(void);

#ifdef __cplusplus
}
#endif

#endif
