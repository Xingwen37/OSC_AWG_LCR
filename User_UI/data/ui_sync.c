#include "data/ui_sync.h"

/* Only define the mutex for POSIX/Windows simulator builds */
#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
pthread_mutex_t g_ui_data_mutex = PTHREAD_MUTEX_INITIALIZER;
#endif
