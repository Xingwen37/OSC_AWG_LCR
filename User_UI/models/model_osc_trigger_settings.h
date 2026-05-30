#ifndef MODEL_OSCILLOSCOPE_TRIGGER_TOOLBAR_H
#define MODEL_OSCILLOSCOPE_TRIGGER_TOOLBAR_H

#include <stdbool.h>

/**
 * 初始化触发设置状态
 */
void model_osc_trigger_settings_init(void);

/**
 * 获取触发设置的可见状态
 * @return 是否可见
 */
bool model_osc_trigger_settings_get_visible(void);

/**
 * 设置触发设置的可见状态
 * @param visible 是否可见
 */
void model_osc_trigger_settings_set_visible(bool visible);

/**
 * 更新触发设置状态
 */
void model_osc_trigger_settings_update(void);

#endif /* MODEL_OSCILLOSCOPE_TRIGGER_TOOLBAR_H */
