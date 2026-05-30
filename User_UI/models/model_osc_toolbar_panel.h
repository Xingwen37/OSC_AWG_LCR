#ifndef MODEL_OSCILLOSCOPE_TOOLBAR_H
#define MODEL_OSCILLOSCOPE_TOOLBAR_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

// 定义示波器工具栏的选项类型
typedef enum {
    OSC_TOOLBAR_VERTICAL = 0,
    OSC_TOOLBAR_HORIZONTAL,
    OSC_TOOLBAR_TRIGGER,
    OSC_TOOLBAR_CURSORS,
    OSC_TOOLBAR_COUNT
} osc_toolbar_option_t;

// 初始化示波器工具栏模型
extern void model_osc_toolbar_panel_init(void);

// 获取当前选中的工具栏选项
extern osc_toolbar_option_t model_osc_toolbar_panel_get_selected(void);

// 设置选中的工具栏选项
extern void model_osc_toolbar_panel_set_selected(osc_toolbar_option_t option);

// 获取工具栏的可见状态
extern bool model_osc_toolbar_panel_get_visible(void);

// 设置工具栏的可见状态
extern void model_osc_toolbar_panel_set_visible(bool visible);

void model_update_osc_cursors_panel(void);

#ifdef __cplusplus
}
#endif

#endif
