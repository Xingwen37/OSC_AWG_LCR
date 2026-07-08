#include "lcr_inject.h"

#include "data/lcr_data.h"

#include <pthread.h>   /* Simulator/compat shim — SRWLOCK-backed mutex */

typedef struct {
    lcr_inject_values_t values;
    bool drift_on;
    bool manual;
    uint32_t dirty;
} lcr_inject_state_t;

/* Baseline seeded with the mock's C-function defaults so a partial first
 * LCR:SET leaves sane values in the unspecified fields. */
static lcr_inject_state_t s_state = {
    .values = {
        .primary = 100.0e-9f,
        .q       = 12.5f,
        .d       = 0.08f,
        .esr     = 1.25f,
        .z       = 159.2f,
        .theta   = -87.1f,
    },
    .drift_on = true,
    .manual   = false,
    .dirty    = 0,
};

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;

void lcr_inject_set_manual(const lcr_inject_values_t *values)
{
    if (values == NULL) return;
    pthread_mutex_lock(&s_lock);
    s_state.values = *values;
    s_state.manual = true;
    s_state.drift_on = false;
    s_state.dirty++;
    pthread_mutex_unlock(&s_lock);
}

void lcr_inject_set_drift(bool on)
{
    pthread_mutex_lock(&s_lock);
    s_state.drift_on = on;
    s_state.dirty++;
    pthread_mutex_unlock(&s_lock);
}

void lcr_inject_get(lcr_inject_values_t *values, bool *drift_on, bool *manual)
{
    pthread_mutex_lock(&s_lock);
    if (values != NULL) *values = s_state.values;
    if (drift_on != NULL) *drift_on = s_state.drift_on;
    if (manual != NULL) *manual = s_state.manual;
    pthread_mutex_unlock(&s_lock);
}

uint32_t lcr_inject_dirty(void)
{
    uint32_t d;
    pthread_mutex_lock(&s_lock);
    d = s_state.dirty;
    pthread_mutex_unlock(&s_lock);
    return d;
}

/* Data-layer primary units per LCR function (matches UI_UNIT_BASE_CAP = nF
 * and UI_UNIT_BASE_IND = mH used by view_lcr_panel's formatter). */
static float lcr_primary_si_scale(void)
{
    lcr_state_t st;
    lcr_data_snapshot(&st);
    switch (st.primary) {
    case LCR_PRIMARY_C: return 1.0e9f;  /* F -> nF */
    case LCR_PRIMARY_L: return 1.0e3f;  /* H -> mH */
    case LCR_PRIMARY_R:
    case LCR_PRIMARY_Z:
    default:            return 1.0f;    /* Ohm -> Ohm */
    }
}

float lcr_inject_primary_si_to_display(float si)
{
    return si * lcr_primary_si_scale();
}

float lcr_inject_primary_display_to_si(float display)
{
    return display / lcr_primary_si_scale();
}
