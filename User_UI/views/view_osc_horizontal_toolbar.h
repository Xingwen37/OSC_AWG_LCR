#ifndef VIEW_OSC_HORIZONTAL_TOOLBAR_H
#define VIEW_OSC_HORIZONTAL_TOOLBAR_H

#include "lvgl/lvgl.h"
#include "data/osc_data.h"

extern lv_obj_t *osc_horizontal_btn_time_dec;
extern lv_obj_t *osc_horizontal_btn_time_inc;
extern lv_obj_t *osc_horizontal_btn_pos_dec;
extern lv_obj_t *osc_horizontal_btn_pos_inc;
extern lv_obj_t *osc_horizontal_btn_acquire[OSC_ACQUIRE_COUNT];
extern lv_obj_t *osc_horizontal_value_time;
extern lv_obj_t *osc_horizontal_value_pos;

/**
 * 创建水平设置界面
 * @param parent 父容器
 * @return 创建的水平设置界面容器
 */
lv_obj_t * view_create_osc_toolbar_horizontal(lv_obj_t * parent);

/**
 * 更新水平工具栏视图
 * @param container 工具栏容器
 */
void view_osc_horizontal_toolbar_update(lv_obj_t * container);

#endif /* VIEW_OSC_HORIZONTAL_TOOLBAR_H */
