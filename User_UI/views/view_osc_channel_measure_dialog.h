#ifndef VIEW_OSC_CHANNEL_MEASURE_DIALOG_H
#define VIEW_OSC_CHANNEL_MEASURE_DIALOG_H

#include "common/ui_conf.h"
#include "models/model_osc_channel_measure_dialog.h"
#include "lvgl/lvgl.h"
#include <stdbool.h>

#define OSC_CHANNEL_MEASURE_ITEM_COUNT 18

extern lv_obj_t *osc_channel_measure_dialog_root;
extern lv_obj_t *osc_channel_measure_dialog_close_btn;
extern lv_obj_t *osc_channel_measure_dialog_clear_btn;
extern lv_obj_t *osc_channel_measure_dialog_tabs[OSC_MEASURE_TAB_COUNT];
extern lv_obj_t *osc_channel_measure_dialog_source_a_btns[UI_CH_COUNT];
extern lv_obj_t *osc_channel_measure_dialog_source_b_btns[UI_CH_COUNT];
extern lv_obj_t *osc_channel_measure_dialog_items[OSC_CHANNEL_MEASURE_ITEM_COUNT];

void view_osc_channel_measure_dialog_init(lv_obj_t *screen);
void view_osc_channel_measure_dialog_set_visible(bool visible);
bool view_osc_channel_measure_dialog_is_visible(void);
void view_osc_channel_measure_dialog_update(void);

#endif /* VIEW_OSC_CHANNEL_MEASURE_DIALOG_H */
