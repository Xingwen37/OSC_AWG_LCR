#ifndef VIEW_OSCILLOSCOPE_WAVEFORM_H
#define VIEW_OSCILLOSCOPE_WAVEFORM_H

#include "lvgl.h"
#include "../common/ui_osc_helper.h"

extern lv_obj_t * oscilloscope_waveform;
extern lv_obj_t * cursor_slider[2][2];
extern lv_obj_t * cursor_line[2][2];
extern lv_obj_t * cursor_label[2][2];
// 波形显示区视图函数

void view_oscilloscope_waveform_init(lv_obj_t *screen);
void view_update_oscilloscope_waveform(void);
void view_create_oscilloscope_waveform_cursor(lv_obj_t *parent, cursor_index_t cursor_index, axis_t axis);

#endif // VIEW_OSCILLOSCOPE_WAVEFORM_H
