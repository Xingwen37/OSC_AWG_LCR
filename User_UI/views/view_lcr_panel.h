#ifndef VIEW_LCR_PANEL_H
#define VIEW_LCR_PANEL_H

#include "lvgl/lvgl.h"
#include <stdbool.h>
#include <stdint.h>

void view_lcr_panel_init(lv_obj_t *screen);
void view_lcr_panel_update(void);
void view_lcr_panel_set_visible(bool visible);
void view_lcr_panel_toggle_result(uint8_t result_index);
bool view_lcr_panel_result_visible(uint8_t result_index);

#endif /* VIEW_LCR_PANEL_H */
