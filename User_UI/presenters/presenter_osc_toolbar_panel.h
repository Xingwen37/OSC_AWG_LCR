#ifndef PRESENTER_OSCILLOSCOPE_TOOLBAR_H
#define PRESENTER_OSCILLOSCOPE_TOOLBAR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl/lvgl.h"
#include "../models/model_osc_toolbar_panel.h"
#include "../views/view_osc_toolbar_panel.h"
#include "../views/view_osc_toolbar_tabs.h"
#include "../models/model_module_switcher.h"

// 初始化示波器导航栏事件处理
extern void event_init_osc_toolbar_tabs(void);

// 处理侧边栏模块切换事件
extern void handle_module_change(module_id_t module);

#ifdef __cplusplus
}
#endif

#endif
