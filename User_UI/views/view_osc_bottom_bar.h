#ifndef VIEW_OSC_BOTTOM_BAR_H
#define VIEW_OSC_BOTTOM_BAR_H

#include "lvgl/lvgl.h"
// 常量数组：定义顺序即显示顺序

extern lv_obj_t *osc_meas_cont[2];
extern lv_obj_t *osc_ch_enable_btn[2];
extern lv_obj_t *view_osc_bottom_bar[2];

void view_osc_bottom_bar_init(lv_obj_t * screen);
void view_osc_bottom_bar_update(void);

#endif
