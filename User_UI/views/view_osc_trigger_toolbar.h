#ifndef VIEW_OSC_TRIGGER_TOOLBAR_H
#define VIEW_OSC_TRIGGER_TOOLBAR_H

#include "lvgl/lvgl.h"
#include "data/osc_data.h"

extern lv_obj_t *osc_trigger_btn_mode[OSC_TRIGGER_MODE_COUNT];
extern lv_obj_t *osc_trigger_btn_source[OSC_TRIGGER_SOURCE_COUNT];
extern lv_obj_t *osc_trigger_btn_slope[OSC_TRIGGER_SLOPE_COUNT];
extern lv_obj_t *osc_trigger_btn_level_dec;
extern lv_obj_t *osc_trigger_btn_level_inc;
extern lv_obj_t *osc_trigger_value_level;

/**
 * 创建触发设置界面
 * @param parent 父容器
 * @return 创建的触发设置界面容器
 */
lv_obj_t * view_create_osc_toolbar_trigger(lv_obj_t * parent);

/**
 * 更新触发工具栏视图
 * @param container 工具栏容器
 */
void view_osc_trigger_toolbar_update(lv_obj_t * container);

#endif /* VIEW_OSC_TRIGGER_TOOLBAR_H */
