#include "data/ui_sync.h"

/* FreeRTOS 路径用临界区，无需 mutex 实体；仅 PC/pthread 路径需要定义。 */
#if LV_USE_OS != LV_OS_FREERTOS

pthread_mutex_t g_ui_data_mutex = PTHREAD_MUTEX_INITIALIZER;

#endif
