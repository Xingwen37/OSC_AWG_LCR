#ifndef PRESENTER_OSC_TOOLBAR_H
#define PRESENTER_OSC_TOOLBAR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl/lvgl.h"
#include "../models/model_osc_toolbar.h"
#include "../views/view_osc_toolbar.h"
#include "../views/view_osc_navigation.h"
#include "../models/model_sidebar.h"

// 初始化示波器导航栏事件处理
extern void event_init_osc_navigation(void);

// 处理侧边栏模块切换事件
extern void handle_sidebar_module_change(ui_sidebar_module_t module);

#ifdef __cplusplus
}
#endif

#endif
