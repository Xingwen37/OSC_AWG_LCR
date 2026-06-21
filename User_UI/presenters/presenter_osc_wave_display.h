#ifndef PRESENTER_OSC_WAVE_DISPLAY_H
#define PRESENTER_OSC_WAVE_DISPLAY_H

#include "../views/view_osc_wave_display.h"

/* 主动重画函数：由 view_update 在版本变化时调用。
 * grid: 刷时间/电压标签的文本与颜色（grid line 端点是静态的，无需动）。
 * wave: 计算两路波形点序列，通过 lv_line_set_points 触发 LVGL dirty 区重绘。 */
void presenter_osc_grid_redraw(void);
void presenter_osc_wave_redraw(void);

int  presenter_osc_cursor_get_pixel(osc_cursor_t cursor, osc_axis_t axis);
void presenter_osc_cursor_move_to_pixel(osc_cursor_t cursor, osc_axis_t axis, int pixel);

void event_init_osc_wave_display(void);

#endif // PRESENTER_OSC_WAVE_DISPLAY_H
