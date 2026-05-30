#ifndef PRESENTER_OSCILLOSCOPE_TRIGGER_TOOLBAR_H
#define PRESENTER_OSCILLOSCOPE_TRIGGER_TOOLBAR_H

#include "lvgl/lvgl.h"

/**
 * 初始化触发设置presenter
 * @param parent 父容器
 */
void presenter_osc_trigger_settings_init(lv_obj_t * parent);

/**
 * 更新触发设置presenter
 */
void presenter_osc_trigger_settings_update(void);

#endif /* PRESENTER_OSCILLOSCOPE_TRIGGER_TOOLBAR_H */
