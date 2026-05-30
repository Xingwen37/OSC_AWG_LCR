#ifndef VIEW_OSCILLOSCOPE_HORIZONTAL_TOOLBAR_H
#define VIEW_OSCILLOSCOPE_HORIZONTAL_TOOLBAR_H

#include "lvgl.h"

/**
 * 创建水平设置界面
 * @param parent 父容器
 * @return 创建的水平设置界面容器
 */
lv_obj_t * view_create_osc_toolbar_horizontal(lv_obj_t * parent);

/**
 * 更新水平工具栏视图
 * @param container 工具栏容器
 */
void view_update_oscilloscope_horizontal_toolbar(lv_obj_t * container);

#endif /* VIEW_OSCILLOSCOPE_HORIZONTAL_TOOLBAR_H */
