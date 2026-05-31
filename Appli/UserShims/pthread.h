/**
 * @file pthread.h
 *
 * Bare-metal pthread shim — overrides newlib's <pthread.h> on the include path
 * because User_UI/data/ui_sync.h pulls in <pthread.h> on the LV_OS_NONE branch.
 * Newlib's pthread.h is gated on _POSIX_THREADS (off in nano profile) and so
 * declares nothing; linking would also fail (no libpthread on this toolchain).
 *
 * We keep the API surface ui_sync.h uses (pthread_mutex_t, the static
 * initializer, lock/unlock) and implement it as a global IRQ-disable critical
 * section. That is the right primitive here: UI data writers run in thread
 * context (lv_timer_handler) and the only contending readers will be ISRs
 * (ADC capture, future signal-path callbacks). __disable_irq()/__enable_irq()
 * delivers mutual exclusion against both with no allocations.
 */
#ifndef PTHREAD_SHIM_H
#define PTHREAD_SHIM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t pthread_mutex_t;

#define PTHREAD_MUTEX_INITIALIZER ((pthread_mutex_t)0)

int pthread_mutex_lock(pthread_mutex_t *mutex);
int pthread_mutex_unlock(pthread_mutex_t *mutex);

#ifdef __cplusplus
}
#endif

#endif /* PTHREAD_SHIM_H */
