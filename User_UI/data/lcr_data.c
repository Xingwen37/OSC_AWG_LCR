#include "data/lcr_data.h"
#include "data/ui_sync.h"

static lcr_state_t s_state;
static bool s_inited = false;

static bool lcr_float_same(float a, float b)
{
    return a == b;
}

static void lcr_set_demo_measurement_for_primary(lcr_primary_t primary)
{
    switch (primary) {
    case LCR_PRIMARY_L:
        s_state.primary_value = 1.23f;
        s_state.q_value = 42.6f;
        s_state.d_value = 0.023f;
        s_state.esr_ohm = 0.48f;
        s_state.z_ohm = 7.73f;
        s_state.theta_deg = 82.4f;
        break;
    case LCR_PRIMARY_C:
        s_state.primary_value = 48025.0f;
        s_state.q_value = 6.37f;
        s_state.d_value = 0.157f;
        s_state.esr_ohm = 15383.0f;
        s_state.z_ohm = 66.279f;
        s_state.theta_deg = -89.753f;
        break;
    case LCR_PRIMARY_R:
        s_state.primary_value = 150.0f;
        s_state.q_value = 0.0f;
        s_state.d_value = 0.0f;
        s_state.esr_ohm = 150.0f;
        s_state.z_ohm = 150.0f;
        s_state.theta_deg = 0.2f;
        break;
    case LCR_PRIMARY_Z:
    default:
        s_state.primary_value = 168.4f;
        s_state.q_value = 1.74f;
        s_state.d_value = 0.57f;
        s_state.esr_ohm = 86.2f;
        s_state.z_ohm = 168.4f;
        s_state.theta_deg = 59.8f;
        break;
    }
}

static void lcr_apply_auto_conditions_for_primary(lcr_primary_t primary)
{
    switch (primary) {
    case LCR_PRIMARY_L:
        s_state.test_freq_hz = 10000.0f;
        s_state.test_level_vrms = 1.0f;
        s_state.equiv = LCR_EQ_SERIES;
        break;
    case LCR_PRIMARY_C:
        s_state.test_freq_hz = 1000.0f;
        s_state.test_level_vrms = 1.0f;
        s_state.equiv = LCR_EQ_SERIES;
        break;
    case LCR_PRIMARY_R:
        s_state.test_freq_hz = 1000.0f;
        s_state.test_level_vrms = 0.3f;
        s_state.equiv = LCR_EQ_SERIES;
        break;
    case LCR_PRIMARY_Z:
    default:
        s_state.test_freq_hz = 1000.0f;
        s_state.test_level_vrms = 1.0f;
        s_state.equiv = LCR_EQ_SERIES;
        break;
    }
}

void lcr_data_init_once(void)
{
    if (s_inited) return;
    s_inited = true;

    s_state.primary = LCR_PRIMARY_C;
    s_state.equiv = LCR_EQ_SERIES;
    s_state.range_mode = LCR_RANGE_AUTO;
    s_state.condition_mode = LCR_COND_AUTO;
    lcr_apply_auto_conditions_for_primary(s_state.primary);
    s_state.is_enabled = true;
    lcr_set_demo_measurement_for_primary(s_state.primary);
    s_state.version = 1;
}

void lcr_data_snapshot(lcr_state_t *out)
{
    UI_LOCK();
    *out = s_state;
    UI_UNLOCK();
}

uint32_t lcr_data_get_version(void)
{
    return UI_ATOMIC_LOAD(&s_state.version);
}

void lcr_data_set_measurement(float primary_value,
                              float q_value,
                              float d_value,
                              float esr_ohm,
                              float z_ohm,
                              float theta_deg)
{
    UI_LOCK();
    if (lcr_float_same(s_state.primary_value, primary_value) &&
        lcr_float_same(s_state.q_value, q_value) &&
        lcr_float_same(s_state.d_value, d_value) &&
        lcr_float_same(s_state.esr_ohm, esr_ohm) &&
        lcr_float_same(s_state.z_ohm, z_ohm) &&
        lcr_float_same(s_state.theta_deg, theta_deg)) {
        UI_UNLOCK();
        return;
    }
    s_state.primary_value = primary_value;
    s_state.q_value = q_value;
    s_state.d_value = d_value;
    s_state.esr_ohm = esr_ohm;
    s_state.z_ohm = z_ohm;
    s_state.theta_deg = theta_deg;
    s_state.version++;
    UI_UNLOCK();
}

void lcr_data_set_primary(lcr_primary_t primary)
{
    if (primary >= LCR_PRIMARY_COUNT) return;
    UI_LOCK();
    if (s_state.primary == primary) {
        UI_UNLOCK();
        return;
    }
    s_state.primary = primary;
    lcr_set_demo_measurement_for_primary(primary);
    if (s_state.condition_mode == LCR_COND_AUTO) {
        lcr_apply_auto_conditions_for_primary(primary);
    }
    s_state.version++;
    UI_UNLOCK();
}

void lcr_data_set_test_freq(float hz)
{
    UI_LOCK();
    if (s_state.test_freq_hz == hz) {
        UI_UNLOCK();
        return;
    }
    s_state.test_freq_hz = hz;
    s_state.condition_mode = LCR_COND_MANUAL;
    s_state.version++;
    UI_UNLOCK();
}

void lcr_data_set_test_level(float vrms)
{
    UI_LOCK();
    if (s_state.test_level_vrms == vrms) {
        UI_UNLOCK();
        return;
    }
    s_state.test_level_vrms = vrms;
    s_state.condition_mode = LCR_COND_MANUAL;
    s_state.version++;
    UI_UNLOCK();
}

void lcr_data_set_equiv(lcr_equiv_t equiv)
{
    if (equiv >= LCR_EQ_COUNT) return;
    UI_LOCK();
    if (s_state.equiv == equiv) {
        UI_UNLOCK();
        return;
    }
    s_state.equiv = equiv;
    s_state.condition_mode = LCR_COND_MANUAL;
    s_state.version++;
    UI_UNLOCK();
}

void lcr_data_set_range_mode(lcr_range_mode_t mode)
{
    if (mode >= LCR_RANGE_COUNT) return;
    UI_LOCK();
    if (s_state.range_mode == mode) {
        UI_UNLOCK();
        return;
    }
    s_state.range_mode = mode;
    s_state.version++;
    UI_UNLOCK();
}

void lcr_data_set_condition_mode(lcr_condition_mode_t mode)
{
    if (mode >= LCR_COND_COUNT) return;
    UI_LOCK();
    if (s_state.condition_mode == mode) {
        UI_UNLOCK();
        return;
    }
    s_state.condition_mode = mode;
    if (mode == LCR_COND_AUTO) {
        lcr_apply_auto_conditions_for_primary(s_state.primary);
    }
    s_state.version++;
    UI_UNLOCK();
}

void lcr_data_set_enabled(bool enabled)
{
    UI_LOCK();
    if (s_state.is_enabled == enabled) {
        UI_UNLOCK();
        return;
    }
    s_state.is_enabled = enabled;
    s_state.version++;
    UI_UNLOCK();
}
