/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    ad9288_test.h
  * @brief   Optional AD9288 scope/capture startup test over ac7100b_ad_da_regs.
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __AD9288_TEST_H__
#define __AD9288_TEST_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "fpga_axil.h"
#include "main.h"
#include <stdint.h>

extern volatile uint32_t g_ad9288_scope_test_phase;
extern volatile uint32_t g_ad9288_scope_test_error;
extern volatile uint32_t g_ad9288_scope_test_last_value;
extern volatile uint32_t g_ad9288_scope_test_last_hal_status;
extern volatile uint32_t g_ad9288_scope_test_case_count;
extern volatile uint32_t g_ad9288_scope_test_pass_count;
extern volatile uint32_t g_ad9288_scope_test_id;
extern volatile uint32_t g_ad9288_scope_test_version;
extern volatile uint32_t g_ad9288_scope_test_status;
extern volatile uint32_t g_ad9288_scope_test_sample_hz;
extern volatile uint32_t g_ad9288_scope_test_frontend;
extern volatile uint32_t g_ad9288_scope_test_scope_status;
extern volatile uint32_t g_ad9288_scope_test_scope_count;
extern volatile uint32_t g_ad9288_scope_test_data_a0;
extern volatile uint32_t g_ad9288_scope_test_data_b0;
extern volatile uint32_t g_ad9288_scope_test_data_a_mid;
extern volatile uint32_t g_ad9288_scope_test_data_b_mid;
extern volatile uint32_t g_ad9288_scope_test_data_a_last;
extern volatile uint32_t g_ad9288_scope_test_data_b_last;
extern volatile uint32_t g_ad9288_scope_test_stats_a;
extern volatile uint32_t g_ad9288_scope_test_stats_b;
extern volatile uint32_t g_ad9288_scope_test_adc_a_minmax;
extern volatile uint32_t g_ad9288_scope_test_adc_b_minmax;
extern volatile uint32_t g_ad9288_scope_test_adc_a_clip;
extern volatile uint32_t g_ad9288_scope_test_adc_b_clip;

void ad9288_scope_startup_test_bus(fpga_axil_bus_id_t bus_id);
void ad9288_scope_startup_test(void);

#ifdef __cplusplus
}
#endif

#endif /* __AD9288_TEST_H__ */
