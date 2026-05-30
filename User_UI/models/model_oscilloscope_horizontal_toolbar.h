#ifndef MODEL_OSCILLOSCOPE_HORIZONTAL_TOOLBAR_H
#define MODEL_OSCILLOSCOPE_HORIZONTAL_TOOLBAR_H

#include <stdbool.h>

/**
 * 初始化水平设置状态
 */
void model_oscilloscope_horizontal_toolbar_init(void);

/**
 * 获取水平设置的可见状态
 * @return 是否可见
 */
bool model_oscilloscope_horizontal_toolbar_get_visible(void);

/**
 * 设置水平设置的可见状态
 * @param visible 是否可见
 */
void model_oscilloscope_horizontal_toolbar_set_visible(bool visible);

/**
 * 更新水平设置状态
 */
void model_oscilloscope_horizontal_toolbar_update(void);

#endif /* MODEL_OSCILLOSCOPE_HORIZONTAL_TOOLBAR_H */
