#ifndef PRESENTER_OSCILLOSCOPE_TOOLBAR_H
#define PRESENTER_OSCILLOSCOPE_TOOLBAR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"
#include "../models/model_oscilloscope_toolbar.h"
#include "../views/view_oscilloscope_toolbar.h"
#include "../views/view_oscilloscope_navigation.h"
#include "../models/model_sidebar_navigation.h"

// 初始化示波器导航栏事件处理
extern void event_init_oscilloscope_navigation(void);

// 处理侧边栏模块切换事件
extern void handle_sidebar_module_change(sidebar_module_t module);

#ifdef __cplusplus
}
#endif

#endif
