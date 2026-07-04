/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    dac8562_test.h
  * @brief   DAC8562 closed-loop register test through FPGA AXI-Lite.
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __DAC8562_TEST_H__
#define __DAC8562_TEST_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "fpga_axil.h"
#include "main.h"
#include <stdint.h>

typedef enum
{
  DAC8562_TEST_IDLE = 0,
  DAC8562_TEST_PASS = 1,
  DAC8562_TEST_FAIL = 2
} dac8562_test_result_t;

typedef enum
{
  DAC8562_TEST_ERR_NONE = 0,
  DAC8562_TEST_ERR_SPI = 1,
  DAC8562_TEST_ERR_ID = 2,
  DAC8562_TEST_ERR_VERSION = 3,
  DAC8562_TEST_ERR_INIT_TIMEOUT = 4,
  DAC8562_TEST_ERR_UPDATE_TIMEOUT = 5,
  DAC8562_TEST_ERR_APPLIED_A = 6,
  DAC8562_TEST_ERR_APPLIED_B = 7,
  DAC8562_TEST_ERR_ZERO_TIMEOUT = 8,
  DAC8562_TEST_ERR_ZERO_A = 9,
  DAC8562_TEST_ERR_ZERO_B = 10,
  DAC8562_TEST_ERR_STATUS = 11,
  DAC8562_TEST_ERR_DATA_A = 12,
  DAC8562_TEST_ERR_DATA_B = 13,
  DAC8562_TEST_ERR_UPDATE_COUNT = 14
} dac8562_test_error_t;

extern volatile uint32_t g_dac8562_test_done;
extern volatile uint32_t g_dac8562_test_result;
extern volatile uint32_t g_dac8562_test_error;
extern volatile uint32_t g_dac8562_test_status;
extern volatile uint32_t g_dac8562_test_id;
extern volatile uint32_t g_dac8562_test_version;
extern volatile uint32_t g_dac8562_test_target_a;
extern volatile uint32_t g_dac8562_test_target_b;
extern volatile uint32_t g_dac8562_test_data_a;
extern volatile uint32_t g_dac8562_test_data_b;
extern volatile uint32_t g_dac8562_test_applied_a;
extern volatile uint32_t g_dac8562_test_applied_b;
extern volatile uint32_t g_dac8562_test_update_count_before;
extern volatile uint32_t g_dac8562_test_update_count;
extern volatile uint32_t g_dac8562_test_zero_status;
extern volatile uint32_t g_dac8562_test_zero_a;
extern volatile uint32_t g_dac8562_test_zero_b;
extern volatile uint32_t g_dac8562_test_last_hal_status;

uint16_t dac8562_voltage_mv_to_code(uint32_t millivolts);
HAL_StatusTypeDef dac8562_set_codes_bus(fpga_axil_bus_id_t bus_id,
                                        uint16_t code_a,
                                        uint16_t code_b);
HAL_StatusTypeDef dac8562_set_codes(uint16_t code_a, uint16_t code_b);
HAL_StatusTypeDef dac8562_zero_outputs_bus(fpga_axil_bus_id_t bus_id);
HAL_StatusTypeDef dac8562_zero_outputs(void);
dac8562_test_result_t dac8562_closed_loop_test_bus(fpga_axil_bus_id_t bus_id);
dac8562_test_result_t dac8562_closed_loop_test(void);
void dac8562_closed_loop_startup_test_bus(fpga_axil_bus_id_t bus_id);
void dac8562_closed_loop_startup_test(void);

#ifdef __cplusplus
}
#endif

#endif /* __DAC8562_TEST_H__ */
