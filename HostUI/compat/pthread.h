/**
 * @file pthread.h
 *
 * Windows pthread shim for the PC simulator.
 *
 * User_UI/data/ui_sync.h includes <pthread.h> on its LV_OS_NONE branch, but
 * the MinGW-w64 toolchain used here is a win32-thread-model build that ships
 * no pthread.h. This shim mirrors the firmware's Appli/UserShims/pthread.h
 * approach: provide exactly the surface ui_sync.h uses (pthread_mutex_t, the
 * static initializer, lock/unlock) and implement it over a Win32 SRWLOCK
 * (see pthread_win32.c).
 *
 * The struct layout intentionally matches SRWLOCK ({ PVOID Ptr }) and
 * PTHREAD_MUTEX_INITIALIZER matches SRWLOCK_INIT ({ 0 }), so no separate
 * one-time initialization is needed.
 */
#ifndef PTHREAD_SHIM_WIN32_H
#define PTHREAD_SHIM_WIN32_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    void *ptr;
} pthread_mutex_t;

#define PTHREAD_MUTEX_INITIALIZER { 0 }

int pthread_mutex_lock(pthread_mutex_t *mutex);
int pthread_mutex_unlock(pthread_mutex_t *mutex);

#ifdef __cplusplus
}
#endif

#endif /* PTHREAD_SHIM_WIN32_H */
