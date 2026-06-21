#ifndef PRESENTER_OSC_HORIZONTAL_TOOLBAR_H
#define PRESENTER_OSC_HORIZONTAL_TOOLBAR_H

#include "lvgl/lvgl.h"

/**
 * 初始化水平设置presenter
 * @param parent 父容器
 */
void presenter_osc_horizontal_toolbar_init(lv_obj_t * parent);

/**
 * 更新水平设置presenter
 */
void presenter_osc_horizontal_toolbar_update(void);

void event_init_osc_horizontal_toolbar(void);

#endif /* PRESENTER_OSC_HORIZONTAL_TOOLBAR_H */
