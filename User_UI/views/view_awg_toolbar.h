#ifndef VIEW_AWG_TOOLBAR_H
#define VIEW_AWG_TOOLBAR_H

#include "lvgl/lvgl.h"
#include "common/ui_awg_meta.h"

#ifdef __cplusplus
extern "C" {
#endif

extern lv_obj_t *view_awg_toolbar;
extern lv_obj_t *awg_toolbar_wave_btns[AWG_WAVE_COUNT];
extern lv_obj_t *awg_toolbar_channel_btns[UI_CH_COUNT];
extern lv_obj_t *awg_toolbar_digit_btns[10];
extern lv_obj_t *awg_toolbar_sign_btn;
extern lv_obj_t *awg_toolbar_decimal_btn;
extern lv_obj_t *awg_toolbar_unit_btn;
extern lv_obj_t *awg_toolbar_delete_btn;
extern lv_obj_t *awg_toolbar_cancel_btn;
extern lv_obj_t *awg_toolbar_enter_btn;

void view_awg_toolbar_init(lv_obj_t *screen);
void view_awg_toolbar_update(void);
void view_awg_toolbar_set_visible(bool visible);
void view_awg_toolbar_set_numeric_input(const char *field, const char *value, bool active);

#ifdef __cplusplus
}
#endif

#endif /* VIEW_AWG_TOOLBAR_H */
