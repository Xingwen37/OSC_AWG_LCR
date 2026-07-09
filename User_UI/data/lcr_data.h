#ifndef LCR_DATA_H
#define LCR_DATA_H

#include "common/ui_lcr_meta.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    lcr_primary_t primary;
    lcr_equiv_t equiv;
    lcr_range_mode_t range_mode;
    lcr_condition_mode_t condition_mode;
    float primary_value;
    float q_value;
    float d_value;
    float esr_ohm;
    float z_ohm;
    float theta_deg;
    float test_freq_hz;
    float test_level_vrms;
    bool is_enabled;
    uint32_t version;
} lcr_state_t;

typedef enum {
    LCR_CUSTOM_PRIMARY = 0,
    LCR_CUSTOM_Q,
    LCR_CUSTOM_D,
    LCR_CUSTOM_ESR,
    LCR_CUSTOM_Z,
    LCR_CUSTOM_THETA,
    LCR_CUSTOM_COUNT
} lcr_custom_target_t;

void lcr_data_init_once(void);
void lcr_data_snapshot(lcr_state_t *out);
uint32_t lcr_data_get_version(void);
bool lcr_data_has_custom_measurements(void);

void lcr_data_set_measurement(float primary_value,
                              float q_value,
                              float d_value,
                              float esr_ohm,
                              float z_ohm,
                              float theta_deg);
void lcr_data_set_primary(lcr_primary_t primary);
void lcr_data_set_test_freq(float hz);
void lcr_data_set_test_level(float vrms);
void lcr_data_set_equiv(lcr_equiv_t equiv);
void lcr_data_set_range_mode(lcr_range_mode_t mode);
void lcr_data_set_condition_mode(lcr_condition_mode_t mode);
void lcr_data_set_enabled(bool enabled);
void lcr_data_set_custom_measurement(lcr_custom_target_t target, float value);

#endif /* LCR_DATA_H */
