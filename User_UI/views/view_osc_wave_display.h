#ifndef VIEW_OSC_WAVE_DISPLAY_H
#define VIEW_OSC_WAVE_DISPLAY_H

#include "lvgl.h"
#include "../common/ui_osc_meta.h"
#include <stdbool.h>

extern lv_obj_t * osc_wave_area;
extern lv_obj_t * osc_grid_t_labels[OSC_GRID_X_STEPS - 1];
extern lv_obj_t * osc_grid_v_labels[OSC_GRID_Y_STEPS - 1];
extern lv_obj_t * osc_wave_line[UI_CH_COUNT];
extern lv_obj_t * osc_cursor_layer;
extern lv_obj_t * osc_cursor_line[OSC_CURSOR_COUNT][OSC_AXIS_COUNT];
extern lv_obj_t * osc_cursor_label[OSC_CURSOR_COUNT][OSC_AXIS_COUNT];
extern lv_obj_t * osc_cursor_hitbox[OSC_CURSOR_COUNT][OSC_AXIS_COUNT];
// 波形显示区视图函数

void view_osc_wave_display_init(lv_obj_t *screen);
void view_osc_wave_display_update(void);
void view_osc_wave_display_create_cursor(lv_obj_t *parent, osc_cursor_t cursor_index, osc_axis_t axis);
int  view_osc_wave_display_get_plot_height(void);
bool view_osc_wave_display_results_visible(void);
void view_osc_wave_display_sync_layout(void);
void view_osc_wave_display_set_cursor_visible(bool visible);

typedef enum {
    OSC_CURSOR_BLOCKER_AWG_CONFIG = 1u << 0,
    OSC_CURSOR_BLOCKER_CHANNEL_CONFIG = 1u << 1,
    OSC_CURSOR_BLOCKER_MEASURE_CONFIG = 1u << 2,
} osc_cursor_blocker_t;

void view_osc_wave_display_set_cursor_blocker(osc_cursor_blocker_t blocker, bool blocked);

#endif // VIEW_OSC_WAVE_DISPLAY_H
