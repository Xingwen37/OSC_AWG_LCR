#ifndef UI_SYNC_H
#define UI_SYNC_H

/* 仅取 OS 选择宏（LV_USE_OS / LV_OS_FREERTOS / LV_OS_NONE），不引入 LVGL 控件/绘制 API，
 * 以保持 data 层与 UI 框架解耦（数据层不直接依赖 LVGL 主头文件）。 */
#include "lvgl/src/lv_conf_internal.h"

/* 跨 OS 数据同步抽象。
 * - PC（LV_OS_NONE / 默认）：pthread mutex
 * - FreeRTOS：临界区
 * UI_ATOMIC_*：版本号等无锁读写，用编译器内建原子操作。 */

#if LV_USE_OS == LV_OS_FREERTOS

#include "FreeRTOS.h"
#include "task.h"

#define UI_LOCK()    taskENTER_CRITICAL()
#define UI_UNLOCK()  taskEXIT_CRITICAL()

#else  /* PC / 无 OS：pthread mutex */

#include <pthread.h>

extern pthread_mutex_t g_ui_data_mutex;

#define UI_LOCK()    pthread_mutex_lock(&g_ui_data_mutex)
#define UI_UNLOCK()  pthread_mutex_unlock(&g_ui_data_mutex)

#endif

/* 无锁原子读写（版本号、双缓冲指针） */
#define UI_ATOMIC_STORE(ptr, val)  __atomic_store_n((ptr), (val), __ATOMIC_RELEASE)
#define UI_ATOMIC_LOAD(ptr)        __atomic_load_n((ptr), __ATOMIC_ACQUIRE)
#define UI_ATOMIC_ADD(ptr, val)    __atomic_add_fetch((ptr), (val), __ATOMIC_RELEASE)

#endif /* UI_SYNC_H */
