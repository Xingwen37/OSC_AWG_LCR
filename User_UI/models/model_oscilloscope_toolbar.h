#ifndef MODEL_OSCILLOSCOPE_TOOLBAR_H
#define MODEL_OSCILLOSCOPE_TOOLBAR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"

// 定义示波器工具栏的选项类型
typedef enum {
    OSC_TOOLBAR_VERTICAL = 0,
    OSC_TOOLBAR_HORIZONTAL,
    OSC_TOOLBAR_TRIGGER,
    OSC_TOOLBAR_CURSORS,
    OSC_TOOLBAR_COUNT
} osc_toolbar_option_t;

// 初始化示波器工具栏模型
extern void model_oscilloscope_toolbar_init(void);

// 获取当前选中的工具栏选项
extern osc_toolbar_option_t model_oscilloscope_toolbar_get_selected(void);

// 设置选中的工具栏选项
extern void model_oscilloscope_toolbar_set_selected(osc_toolbar_option_t option);

// 获取工具栏的可见状态
extern bool model_oscilloscope_toolbar_get_visible(void);

// 设置工具栏的可见状态
extern void model_oscilloscope_toolbar_set_visible(bool visible);

void model_update_oscilloscope_cursor_toolbar(void);

#ifdef __cplusplus
}
#endif

#endif
