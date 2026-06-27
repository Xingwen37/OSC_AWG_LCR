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

#include "main.h"
#include <stdint.h>

extern volatile uint32_t g_ad9708_test_phase;
extern volatile uint32_t g_ad9708_test_error;
extern volatile uint32_t g_ad9708_test_last_value;
extern volatile uint32_t g_ad9708_test_last_hal_status;

void ad9708_full_startup_test(void);
void ad9708_scope_sweep_test(void);

#ifdef __cplusplus
}
#endif

#endif /* __AD9708_TEST_H__ */
