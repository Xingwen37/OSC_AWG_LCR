#ifndef VIEW_AWG_CONFIG_MODAL_H
#define VIEW_AWG_CONFIG_MODAL_H

#include "common/ui_awg_meta.h"
#include "lvgl/lvgl.h"
#include <stdbool.h>

extern lv_obj_t *view_awg_config_modal;
extern lv_obj_t *awg_config_modal_btn_close;
extern lv_obj_t *awg_config_modal_panels[UI_CH_COUNT];
extern lv_obj_t *awg_config_modal_output_btns[UI_CH_COUNT];
extern lv_obj_t *awg_config_modal_wave_btns[UI_CH_COUNT];
extern lv_obj_t *awg_config_modal_freq_values[UI_CH_COUNT];
extern lv_obj_t *awg_config_modal_vpp_values[UI_CH_COUNT];
extern lv_obj_t *awg_config_modal_offset_values[UI_CH_COUNT];
extern lv_obj_t *awg_config_modal_phase_values[UI_CH_COUNT];
extern lv_obj_t *awg_config_modal_freq_mode_btns[UI_CH_COUNT][2];
extern lv_obj_t *awg_config_modal_level_mode_btns[UI_CH_COUNT][4];

void view_awg_config_modal_init(lv_obj_t *screen);
void view_awg_config_modal_set_visible(bool visible);
bool view_awg_config_modal_is_visible(void);
void view_awg_config_modal_update(void);
void view_awg_config_modal_set_freq_mode(ui_channel_t channel, bool period_mode);
void view_awg_config_modal_set_level_mode(ui_channel_t channel, bool high_low_mode);
bool view_awg_config_modal_get_freq_mode(ui_channel_t channel);
bool view_awg_config_modal_get_level_mode(ui_channel_t channel);
void view_awg_config_modal_set_numeric_edit(ui_channel_t channel, int target,
                                            const char *value,
                                            const char *unit,
                                            bool active);
void view_awg_config_modal_set_numeric_unit(ui_channel_t channel, int target,
                                            const char *unit,
                                            float multiplier);

#endif /* VIEW_AWG_CONFIG_MODAL_H */
