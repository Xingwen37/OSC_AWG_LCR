#ifndef VIEW_OSC_CURSOR_TOOLBAR_H
#define VIEW_OSC_CURSOR_TOOLBAR_H

#include "common/ui_osc_meta.h"
#include "lvgl/lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

extern lv_obj_t *osc_toolbar_cursors;
extern lv_obj_t *osc_cursor_btn_ch[UI_CH_COUNT];
extern lv_obj_t *osc_cursor_btn_axis[OSC_CURSOR_COUNT][OSC_AXIS_COUNT];
extern lv_obj_t *osc_cursor_trim_slider[OSC_CURSOR_COUNT];
extern lv_obj_t *cursor_data_label[OSC_CURSOR_DATA_COUNT];

lv_obj_t *view_create_osc_toolbar_cursors(lv_obj_t *parent);
void view_osc_cursor_toolbar_update(void);
void view_osc_cursor_toolbar_update_border_color(void);
void view_osc_cursor_toolbar_update_axis(osc_cursor_t cursor_index, osc_axis_t axis);

#ifdef __cplusplus
}
#endif

#endif /* VIEW_OSC_CURSOR_TOOLBAR_H */
