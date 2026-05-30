#ifndef MODEL_OSCILLOSCOPE_VERTICAL_TOOLBAR_H
#define MODEL_OSCILLOSCOPE_VERTICAL_TOOLBAR_H

#include <stdbool.h>

/**
 * 初始化垂直设置状态
 */
void model_oscilloscope_vertical_toolbar_init(void);

/**
 * 获取垂直设置的可见状态
 * @return 是否可见
 */
bool model_oscilloscope_vertical_toolbar_get_visible(void);

/**
 * 设置垂直设置的可见状态
 * @param visible 是否可见
 */
void model_oscilloscope_vertical_toolbar_set_visible(bool visible);

/**
 * 更新垂直设置状态
 */
void model_oscilloscope_vertical_toolbar_update(void);

#endif /* MODEL_OSCILLOSCOPE_VERTICAL_TOOLBAR_H */
