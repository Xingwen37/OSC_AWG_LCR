#include "pthread.h"
#include "cmsis_compiler.h"

static volatile uint32_t s_nest;
static volatile uint32_t s_saved_primask;

int pthread_mutex_lock(pthread_mutex_t *mutex)
{
    (void)mutex;
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    if (s_nest == 0) {
        s_saved_primask = primask;
    }
    s_nest++;
    return 0;
}

int pthread_mutex_unlock(pthread_mutex_t *mutex)
{
    (void)mutex;
    if (s_nest == 0) {
        return 0;
    }
    s_nest--;
    if (s_nest == 0 && (s_saved_primask & 1u) == 0u) {
        __enable_irq();
    }
    return 0;
}
