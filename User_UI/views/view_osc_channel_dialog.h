#ifndef VIEW_OSC_CHANNEL_DIALOG_H
#define VIEW_OSC_CHANNEL_DIALOG_H

#include "common/ui_conf.h"
#include "data/osc_data.h"
#include "lvgl/lvgl.h"
#include <stdbool.h>

extern lv_obj_t *osc_channel_dialog_root;
extern lv_obj_t *osc_channel_dialog_close_btn;
extern lv_obj_t *osc_channel_dialog_tabs[UI_CH_COUNT];
extern lv_obj_t *osc_channel_dialog_display_btns[2];
extern lv_obj_t *osc_channel_dialog_scale_dec_btn;
extern lv_obj_t *osc_channel_dialog_scale_value;
extern lv_obj_t *osc_channel_dialog_scale_inc_btn;
extern lv_obj_t *osc_channel_dialog_offset_dec_btn;
extern lv_obj_t *osc_channel_dialog_offset_value;
extern lv_obj_t *osc_channel_dialog_offset_inc_btn;
extern lv_obj_t *osc_channel_dialog_probe_gain_btn;
extern lv_obj_t *osc_channel_dialog_measure_btn;
extern lv_obj_t *osc_channel_dialog_coupling_btns[OSC_COUPLING_COUNT];

void view_osc_channel_dialog_init(lv_obj_t *screen);
void view_osc_channel_dialog_set_visible(bool visible);
bool view_osc_channel_dialog_is_visible(void);
void view_osc_channel_dialog_update(void);

#endif /* VIEW_OSC_CHANNEL_DIALOG_H */
