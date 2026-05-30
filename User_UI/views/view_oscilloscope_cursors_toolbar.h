#ifndef VIEW_OSCILLOSCOPE_CURSORS_TOOLBAR_H
#define VIEW_OSCILLOSCOPE_CURSORS_TOOLBAR_H

#include "lvgl.h"
#include "../common/ui_helpers.h"

#ifdef __cplusplus
extern "C" {
#endif

extern lv_obj_t * osc_toolbar_cursors;
extern lv_obj_t * cursor_data_label[7];

/**
 * 创建光标设置界面
 * @param parent 父容器
 * @return 创建的光标设置界面容器
 */
lv_obj_t * view_create_osc_toolbar_cursors(lv_obj_t * parent);

/**
 * 更新光标设置界面
 * @param container 光标设置界面容器
 */
void view_update_oscilloscope_cursor_toolbar();

void view_update_oscilloscope_cursor_toolbar_border_color(void);
void view_update_oscilloscope_cursor_toolbar_axis(cursor_index_t cursor_index, axis_t axis);


#ifdef __cplusplus
}
#endif

#endif /* VIEW_OSCILLOSCOPE_CURSORS_TOOLBAR_H */
