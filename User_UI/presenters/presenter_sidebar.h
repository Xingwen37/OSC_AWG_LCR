#ifndef PRESENTER_SIDEBAR_H
#define PRESENTER_SIDEBAR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl/lvgl.h"
#include "../models/model_sidebar.h"
#include "../views/view_sidebar.h"


// 初始化导航栏事件处理
extern void event_init_sidebar(void);

#ifdef __cplusplus
}
#endif

#endif
