#ifndef VIEW_LCR_BOTTOM_BAR_H
#define VIEW_LCR_BOTTOM_BAR_H

#include "lvgl/lvgl.h"

extern lv_obj_t *view_lcr_bottom_bar;

void view_lcr_bottom_bar_init(lv_obj_t *screen);
void view_lcr_bottom_bar_update(void);

#endif /* VIEW_LCR_BOTTOM_BAR_H */
