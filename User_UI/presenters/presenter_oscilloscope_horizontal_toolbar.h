#ifndef PRESENTER_OSCILLOSCOPE_HORIZONTAL_TOOLBAR_H
#define PRESENTER_OSCILLOSCOPE_HORIZONTAL_TOOLBAR_H

#include "lvgl.h"

/**
 * 初始化水平设置presenter
 * @param parent 父容器
 */
void presenter_oscilloscope_horizontal_toolbar_init(lv_obj_t * parent);

/**
 * 更新水平设置presenter
 */
void presenter_oscilloscope_horizontal_toolbar_update(void);

#endif /* PRESENTER_OSCILLOSCOPE_HORIZONTAL_TOOLBAR_H */
