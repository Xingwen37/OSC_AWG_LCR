#ifndef PRESENTER_OSC_VERTICAL_TOOLBAR_H
#define PRESENTER_OSC_VERTICAL_TOOLBAR_H

#include "lvgl/lvgl.h"

/**
 * 初始化垂直设置presenter
 * @param parent 父容器
 */
void presenter_osc_vertical_toolbar_init(lv_obj_t * parent);

/**
 * 更新垂直设置presenter
 */
void presenter_osc_vertical_toolbar_update(void);

void event_init_osc_vertical_toolbar(void);

#endif /* PRESENTER_OSC_VERTICAL_TOOLBAR_H */
