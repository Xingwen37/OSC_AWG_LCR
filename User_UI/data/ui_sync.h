#ifndef UI_SYNC_H
#define UI_SYNC_H

/* 拉入 LV_OS_* 枚举与 LV_USE_OS 当前值。
 * 不 include lvgl.h（违反 data/ 层边界规则），只取 conf_internal 的预处理常量。 */
#include "lvgl/src/lv_conf_internal.h"

#if defined(LV_USE_OS) && defined(LV_OS_FREERTOS) && (LV_USE_OS == LV_OS_FREERTOS)
  /* FreeRTOS: use critical sections */
  #include "FreeRTOS.h"
  #include "task.h"
  #define UI_LOCK()       taskENTER_CRITICAL()
  #define UI_UNLOCK()     taskEXIT_CRITICAL()

#elif defined(LV_USE_OS) && defined(LV_OS_NONE) && (LV_USE_OS == LV_OS_NONE)
  /* Bare-metal single-threaded: no locking needed.
   * If ISRs write to data layer in the future, replace with __disable_irq()/__enable_irq(). */
  #define UI_LOCK()       ((void)0)
  #define UI_UNLOCK()     ((void)0)

#elif defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
  /* POSIX / Windows simulator: use pthread mutex */
  #include <pthread.h>
  extern pthread_mutex_t g_ui_data_mutex;
  #define UI_LOCK()       pthread_mutex_lock(&g_ui_data_mutex)
  #define UI_UNLOCK()     pthread_mutex_unlock(&g_ui_data_mutex)

#else
  /* Fallback: no-op (assume single-threaded) */
  #define UI_LOCK()       ((void)0)
  #define UI_UNLOCK()     ((void)0)
#endif

#define UI_ATOMIC_STORE_PTR(p, v)   __atomic_store_n((p), (v), __ATOMIC_RELEASE)
#define UI_ATOMIC_LOAD_PTR(p)       __atomic_load_n((p), __ATOMIC_ACQUIRE)
#define UI_ATOMIC_STORE_U32(p, v)   __atomic_store_n((p), (v), __ATOMIC_RELEASE)
#define UI_ATOMIC_LOAD_U32(p)       __atomic_load_n((p), __ATOMIC_ACQUIRE)
#define UI_ATOMIC_INC_U32(p)        __atomic_add_fetch((p), 1, __ATOMIC_RELEASE)

#endif /* UI_SYNC_H */
