#ifndef VIEW_OSC_WAVE_DISPLAY_H
#define VIEW_OSC_WAVE_DISPLAY_H

#include "lvgl.h"
#include "../common/ui_osc_meta.h"

extern lv_obj_t * osc_wave_area;
extern lv_obj_t * osc_grid_t_labels[OSC_GRID_X_STEPS - 1];
extern lv_obj_t * osc_grid_v_labels[OSC_GRID_Y_STEPS - 1];
extern lv_obj_t * osc_wave_line[UI_CH_COUNT];
extern lv_obj_t * osc_cursor_line[OSC_CURSOR_COUNT][OSC_AXIS_COUNT];
extern lv_obj_t * osc_cursor_label[OSC_CURSOR_COUNT][OSC_AXIS_COUNT];
// 波形显示区视图函数

void view_osc_wave_display_init(lv_obj_t *screen);
void view_osc_wave_display_update(void);
void view_osc_wave_display_create_cursor(lv_obj_t *parent, osc_cursor_t cursor_index, osc_axis_t axis);

#endif // VIEW_OSC_WAVE_DISPLAY_H
