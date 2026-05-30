#ifndef VIEW_OSCILLOSCOPE_VERTICAL_TOOLBAR_H
#define VIEW_OSCILLOSCOPE_VERTICAL_TOOLBAR_H

#include "lvgl.h"

/**
 * 创建垂直设置界面
 * @param parent 父容器
 * @return 创建的垂直设置界面容器
 */
lv_obj_t * view_create_osc_toolbar_vertical(lv_obj_t * parent);

/**
 * 更新垂直工具栏视图
 * @param container 工具栏容器
 */
void view_update_oscilloscope_vertical_toolbar(lv_obj_t * container);

#endif /* VIEW_OSCILLOSCOPE_VERTICAL_TOOLBAR_H */
