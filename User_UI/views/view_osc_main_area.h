#ifndef VIEW_OSCILLOSCOPE_WAVEFORM_H
#define VIEW_OSCILLOSCOPE_WAVEFORM_H

#include "lvgl.h"
#include "../common/ui_osc_types.h"

extern lv_obj_t * osc_main_area;
extern lv_obj_t * cursor_slider[2][2];
extern lv_obj_t * cursor_line[2][2];
extern lv_obj_t * cursor_label[2][2];
// 波形显示区视图函数

void view_osc_main_area_init(lv_obj_t *screen);
void view_update_osc_main_area(void);
void view_create_osc_main_area_cursor(lv_obj_t *parent, cursor_index_t cursor_index, axis_t axis);

#endif // VIEW_OSCILLOSCOPE_WAVEFORM_H
