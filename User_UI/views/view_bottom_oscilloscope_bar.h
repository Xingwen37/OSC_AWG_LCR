#ifndef VIEW_BOTTOM_OSCILLOSCOPE_BAR_H
#define VIEW_BOTTOM_OSCILLOSCOPE_BAR_H

#include "lvgl.h"
// 常量数组：定义顺序即显示顺序

extern lv_obj_t *osc_meas_cont[2];
extern lv_obj_t *osc_ch_enable_btn[2];

void view_bottom_oscilloscope_bar_init(lv_obj_t * screen);
void view_update_bottom_oscilloscope_bar(void);

#endif
