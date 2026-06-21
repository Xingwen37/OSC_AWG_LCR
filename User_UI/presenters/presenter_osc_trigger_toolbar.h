#ifndef PRESENTER_OSC_TRIGGER_TOOLBAR_H
#define PRESENTER_OSC_TRIGGER_TOOLBAR_H

#include "lvgl/lvgl.h"

/**
 * 初始化触发设置presenter
 * @param parent 父容器
 */
void presenter_osc_trigger_toolbar_init(lv_obj_t * parent);

/**
 * 更新触发设置presenter
 */
void presenter_osc_trigger_toolbar_update(void);

void event_init_osc_trigger_toolbar(void);

#endif /* PRESENTER_OSC_TRIGGER_TOOLBAR_H */
