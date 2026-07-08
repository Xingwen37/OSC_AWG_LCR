/* SRWLOCK-backed implementation of the pthread mutex shim (see pthread.h). */
#include "pthread.h"

#include <windows.h>
#include <assert.h>

/* pthread_mutex_t must alias SRWLOCK bit-for-bit: the zero initializer of the
 * shim struct doubles as SRWLOCK_INIT. */
_Static_assert(sizeof(pthread_mutex_t) == sizeof(SRWLOCK),
               "pthread_mutex_t must have SRWLOCK layout");

int pthread_mutex_lock(pthread_mutex_t *mutex)
{
    AcquireSRWLockExclusive((PSRWLOCK)mutex);
    return 0;
}

int pthread_mutex_unlock(pthread_mutex_t *mutex)
{
    ReleaseSRWLockExclusive((PSRWLOCK)mutex);
    return 0;
}
