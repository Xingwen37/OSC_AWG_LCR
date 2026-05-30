#ifndef PRESENTER_SIDEBAR_NAVIGATION_H
#define PRESENTER_SIDEBAR_NAVIGATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl/lvgl.h"
#include "../models/model_module_switcher.h"
#include "../views/view_module_switcher.h"


// 初始化导航栏事件处理
extern void event_init_module_switcher(void);

#ifdef __cplusplus
}
#endif

#endif
