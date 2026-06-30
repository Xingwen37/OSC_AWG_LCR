#ifndef VIEW_LCR_TOOLBAR_H
#define VIEW_LCR_TOOLBAR_H

#include "lvgl/lvgl.h"
#include <stdbool.h>

extern lv_obj_t *view_lcr_toolbar;

void view_lcr_toolbar_init(lv_obj_t *screen);
void view_lcr_toolbar_set_visible(bool visible);
void view_lcr_toolbar_update(void);

#endif /* VIEW_LCR_TOOLBAR_H */
