/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    ad9708_test.h
  * @brief   Optional AD9708 full-startup test entry.
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __AD9708_TEST_H__
#define __AD9708_TEST_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "ad9708.h"
#include "main.h"
#include <stdint.h>

extern volatile uint32_t g_ad9708_test_phase;
extern volatile uint32_t g_ad9708_test_error;
extern volatile uint32_t g_ad9708_test_last_value;
extern volatile uint32_t g_ad9708_test_last_hal_status;
extern volatile uint32_t g_ad9708_test_case_count;
extern volatile uint32_t g_ad9708_test_pass_count;
extern volatile uint32_t g_ad9708_test_id;
extern volatile uint32_t g_ad9708_test_version;
extern volatile uint32_t g_ad9708_test_status;
extern volatile uint32_t g_ad9708_test_sample_hz;
extern volatile uint32_t g_ad9708_test_dac1_cfg;
extern volatile uint32_t g_ad9708_test_dac2_cfg;
extern volatile uint32_t g_ad9708_test_dac1_ftw_lo;
extern volatile uint32_t g_ad9708_test_dac1_ftw_hi;
extern volatile uint32_t g_ad9708_test_dac2_ftw_lo;
extern volatile uint32_t g_ad9708_test_dac2_ftw_hi;
extern volatile uint32_t g_ad9708_test_scope_status;
extern volatile uint32_t g_ad9708_test_iq_status;
extern volatile uint32_t g_ad9708_test_sample_count;
extern volatile uint32_t g_ad9708_test_cycle_count;
extern volatile uint32_t g_ad9708_test_iq_i_a_lo;
extern volatile uint32_t g_ad9708_test_iq_q_a_lo;
extern volatile uint32_t g_ad9708_test_iq_i_b_lo;
extern volatile uint32_t g_ad9708_test_iq_q_b_lo;
extern volatile uint32_t g_ad9708_test_mag_a;
extern volatile uint32_t g_ad9708_test_phase_a;
extern volatile uint32_t g_ad9708_test_mag_b;
extern volatile uint32_t g_ad9708_test_phase_b;
extern volatile uint32_t g_ad9708_test_capture_status;
extern volatile uint32_t g_ad9708_test_capture_data;
extern volatile uint32_t g_ad9708_test_spi5_probe_id;
extern volatile uint32_t g_ad9708_test_spi5_probe_error;
extern volatile uint32_t g_ad9708_test_spi5_probe_hal_status;
extern volatile uint32_t g_ad9708_test_probe_id[4];
extern volatile uint32_t g_ad9708_test_probe_error[4];
extern volatile uint32_t g_ad9708_test_probe_hal_status[4];

void ad9708_full_startup_test_bus(ad9708_bus_id_t bus_id);
void ad9708_full_startup_test(void);
void ad9708_scope_sweep_test_bus(ad9708_bus_id_t bus_id);
void ad9708_scope_sweep_test(void);

#ifdef __cplusplus
}
#endif

#endif /* __AD9708_TEST_H__ */
