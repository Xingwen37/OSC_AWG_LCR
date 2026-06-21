#ifndef VIEW_OSC_VERTICAL_TOOLBAR_H
#define VIEW_OSC_VERTICAL_TOOLBAR_H

#include "lvgl/lvgl.h"
#include "common/ui_conf.h"
#include "data/osc_data.h"

extern lv_obj_t *osc_vertical_btn_ch[UI_CH_COUNT];
extern lv_obj_t *osc_vertical_btn_scale_dec;
extern lv_obj_t *osc_vertical_btn_scale_inc;
extern lv_obj_t *osc_vertical_btn_offset_dec;
extern lv_obj_t *osc_vertical_btn_offset_inc;
extern lv_obj_t *osc_vertical_btn_coupling[OSC_COUPLING_COUNT];
extern lv_obj_t *osc_vertical_value_scale;
extern lv_obj_t *osc_vertical_value_offset;

/**
 * 创建垂直设置界面
 * @param parent 父容器
 * @return 创建的垂直设置界面容器
 */
lv_obj_t * view_create_osc_toolbar_vertical(lv_obj_t * parent);

/**
 * 更新垂直工具栏视图
 * @param container 工具栏容器
 */
void view_osc_vertical_toolbar_update(lv_obj_t * container);

#endif /* VIEW_OSC_VERTICAL_TOOLBAR_H */
