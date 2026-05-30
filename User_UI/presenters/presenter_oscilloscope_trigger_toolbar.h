#ifndef PRESENTER_OSCILLOSCOPE_TRIGGER_TOOLBAR_H
#define PRESENTER_OSCILLOSCOPE_TRIGGER_TOOLBAR_H

#include "lvgl.h"

/**
 * 初始化触发设置presenter
 * @param parent 父容器
 */
void presenter_oscilloscope_trigger_toolbar_init(lv_obj_t * parent);

/**
 * 更新触发设置presenter
 */
void presenter_oscilloscope_trigger_toolbar_update(void);

#endif /* PRESENTER_OSCILLOSCOPE_TRIGGER_TOOLBAR_H */
