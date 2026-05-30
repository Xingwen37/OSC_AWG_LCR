#ifndef PRESENTER_OSCILLOSCOPE_HORIZONTAL_TOOLBAR_H
#define PRESENTER_OSCILLOSCOPE_HORIZONTAL_TOOLBAR_H

#include "lvgl/lvgl.h"

/**
 * 初始化水平设置presenter
 * @param parent 父容器
 */
void presenter_osc_horizontal_settings_init(lv_obj_t * parent);

/**
 * 更新水平设置presenter
 */
void presenter_osc_horizontal_settings_update(void);

#endif /* PRESENTER_OSCILLOSCOPE_HORIZONTAL_TOOLBAR_H */
