/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    dac8562_test.c
  * @brief   DAC8562 closed-loop register test through FPGA AXI-Lite.
  ******************************************************************************
  */
/* USER CODE END Header */

#include "dac8562_test.h"

#include "ac7100b_ad_da_regs.h"

#define DAC8562_CONTROL_MODE_MANUAL     0x00000000UL
#define DAC8562_IDLE_MASK               (AC7100B_DAC8562_STATUS_BUSY | \
                                         AC7100B_DAC8562_STATUS_PENDING_A | \
                                         AC7100B_DAC8562_STATUS_PENDING_B)
#define DAC8562_WAIT_RETRIES            100U
#define DAC8562_WAIT_DELAY_MS           2U

volatile uint32_t g_dac8562_test_done;
volatile uint32_t g_dac8562_test_result;
volatile uint32_t g_dac8562_test_error;
volatile uint32_t g_dac8562_test_status;
volatile uint32_t g_dac8562_test_id;
volatile uint32_t g_dac8562_test_version;
volatile uint32_t g_dac8562_test_target_a;
volatile uint32_t g_dac8562_test_target_b;
volatile uint32_t g_dac8562_test_data_a;
volatile uint32_t g_dac8562_test_data_b;
volatile uint32_t g_dac8562_test_applied_a;
volatile uint32_t g_dac8562_test_applied_b;
volatile uint32_t g_dac8562_test_update_count_before;
volatile uint32_t g_dac8562_test_update_count;
volatile uint32_t g_dac8562_test_zero_status;
volatile uint32_t g_dac8562_test_zero_a;
volatile uint32_t g_dac8562_test_zero_b;
volatile uint32_t g_dac8562_test_last_hal_status;

static HAL_StatusTypeDef init_dac_channel(fpga_axil_channel_t *ch,
                                          fpga_axil_bus_id_t bus_id)
{
  return fpga_axil_channel_init_bus(ch, bus_id, &g_dac8562_test_last_hal_status);
}

static dac8562_test_result_t fail_test(dac8562_test_error_t error)
{
  g_dac8562_test_error = (uint32_t)error;
  g_dac8562_test_result = DAC8562_TEST_FAIL;
  return DAC8562_TEST_FAIL;
}

static HAL_StatusTypeDef read_status(fpga_axil_channel_t *ch, uint32_t *status)
{
  HAL_StatusTypeDef ret = fpga_axil_read32(ch,
                                           AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_STATUS),
                                           status);
  if (ret == HAL_OK)
  {
    g_dac8562_test_status = *status;
  }
  return ret;
}

static HAL_StatusTypeDef wait_status_mask(fpga_axil_channel_t *ch,
                                          uint32_t mask,
                                          uint32_t expected)
{
  uint32_t status = 0U;
  for (uint32_t i = 0U; i < DAC8562_WAIT_RETRIES; ++i)
  {
    if (read_status(ch, &status) != HAL_OK)
    {
      return HAL_ERROR;
    }
    if ((status & mask) == expected)
    {
      return HAL_OK;
    }
    HAL_Delay(DAC8562_WAIT_DELAY_MS);
  }
  return HAL_TIMEOUT;
}

static HAL_StatusTypeDef wait_ready(fpga_axil_channel_t *ch)
{
  return wait_status_mask(ch,
                          AC7100B_DAC8562_STATUS_BUSY |
                          AC7100B_DAC8562_STATUS_INITIALIZED,
                          AC7100B_DAC8562_STATUS_INITIALIZED);
}

static HAL_StatusTypeDef wait_idle(fpga_axil_channel_t *ch)
{
  return wait_status_mask(ch, DAC8562_IDLE_MASK, 0U);
}

static HAL_StatusTypeDef dac8562_clear_error(fpga_axil_channel_t *ch)
{
  return fpga_axil_write32(ch,
                           AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_CONTROL),
                           DAC8562_CONTROL_MODE_MANUAL |
                           AC7100B_DAC8562_CONTROL_CLEAR_ERROR,
                           0xFU);
}

static HAL_StatusTypeDef dac8562_set_codes_on_channel(fpga_axil_channel_t *ch,
                                                      uint16_t code_a,
                                                      uint16_t code_b)
{
  if (wait_ready(ch) != HAL_OK)
  {
    return HAL_TIMEOUT;
  }
  if (dac8562_clear_error(ch) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (fpga_axil_write32(ch, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_DATA_A),
                        code_a, 0x3U) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (fpga_axil_write32(ch, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_DATA_B),
                        code_b, 0x3U) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (fpga_axil_write32(ch, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_CONTROL),
                        DAC8562_CONTROL_MODE_MANUAL |
                        AC7100B_DAC8562_CONTROL_UPDATE_ALL,
                        0xFU) != HAL_OK)
  {
    return HAL_ERROR;
  }
  return wait_idle(ch);
}

static HAL_StatusTypeDef dac8562_zero_outputs_on_channel(fpga_axil_channel_t *ch)
{
  if (wait_ready(ch) != HAL_OK)
  {
    return HAL_TIMEOUT;
  }
  if (fpga_axil_write32(ch, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_CONTROL),
                        DAC8562_CONTROL_MODE_MANUAL |
                        AC7100B_DAC8562_CONTROL_ZERO_ALL,
                        0xFU) != HAL_OK)
  {
    return HAL_ERROR;
  }
  return wait_idle(ch);
}

uint16_t dac8562_voltage_mv_to_code(uint32_t millivolts)
{
  if (millivolts >= 2500UL)
  {
    return 0xFFFFU;
  }
  return (uint16_t)(((millivolts * 65535UL) + 1250UL) / 2500UL);
}

HAL_StatusTypeDef dac8562_set_codes_bus(fpga_axil_bus_id_t bus_id,
                                        uint16_t code_a,
                                        uint16_t code_b)
{
  fpga_axil_channel_t ch;

  if (init_dac_channel(&ch, bus_id) != HAL_OK)
  {
    return HAL_ERROR;
  }
  return dac8562_set_codes_on_channel(&ch, code_a, code_b);
}

HAL_StatusTypeDef dac8562_set_codes(uint16_t code_a, uint16_t code_b)
{
  return dac8562_set_codes_bus(FPGA_AXIL_BUS_SPI2, code_a, code_b);
}

HAL_StatusTypeDef dac8562_zero_outputs_bus(fpga_axil_bus_id_t bus_id)
{
  fpga_axil_channel_t ch;

  if (init_dac_channel(&ch, bus_id) != HAL_OK)
  {
    return HAL_ERROR;
  }
  return dac8562_zero_outputs_on_channel(&ch);
}

HAL_StatusTypeDef dac8562_zero_outputs(void)
{
  return dac8562_zero_outputs_bus(FPGA_AXIL_BUS_SPI2);
}

dac8562_test_result_t dac8562_closed_loop_test_bus(fpga_axil_bus_id_t bus_id)
{
  fpga_axil_channel_t ch;
  uint32_t data = 0U;
  const uint16_t target_a = dac8562_voltage_mv_to_code(625U);
  const uint16_t target_b = dac8562_voltage_mv_to_code(1250U);

  g_dac8562_test_done = 0U;
  g_dac8562_test_result = DAC8562_TEST_IDLE;
  g_dac8562_test_error = DAC8562_TEST_ERR_NONE;
  g_dac8562_test_status = 0U;
  g_dac8562_test_id = 0U;
  g_dac8562_test_version = 0U;
  g_dac8562_test_target_a = target_a;
  g_dac8562_test_target_b = target_b;
  g_dac8562_test_data_a = 0U;
  g_dac8562_test_data_b = 0U;
  g_dac8562_test_applied_a = 0U;
  g_dac8562_test_applied_b = 0U;
  g_dac8562_test_update_count_before = 0U;
  g_dac8562_test_update_count = 0U;
  g_dac8562_test_zero_status = 0U;
  g_dac8562_test_zero_a = 0xFFFFFFFFUL;
  g_dac8562_test_zero_b = 0xFFFFFFFFUL;

  if (init_dac_channel(&ch, bus_id) != HAL_OK)
  {
    return fail_test(DAC8562_TEST_ERR_SPI);
  }
  if (fpga_axil_read32(&ch, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_ID), &data) != HAL_OK)
  {
    return fail_test(DAC8562_TEST_ERR_SPI);
  }
  g_dac8562_test_id = data;
  if (data != AC7100B_AD_DA_ID_VALUE)
  {
    return fail_test(DAC8562_TEST_ERR_ID);
  }
  if (fpga_axil_read32(&ch, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_VERSION), &data) != HAL_OK)
  {
    return fail_test(DAC8562_TEST_ERR_SPI);
  }
  g_dac8562_test_version = data;
  if (data != AC7100B_AD_DA_VERSION_VALUE)
  {
    return fail_test(DAC8562_TEST_ERR_VERSION);
  }
  if (wait_ready(&ch) != HAL_OK)
  {
    return fail_test(DAC8562_TEST_ERR_INIT_TIMEOUT);
  }
  if (dac8562_clear_error(&ch) != HAL_OK)
  {
    return fail_test(DAC8562_TEST_ERR_SPI);
  }
  if (fpga_axil_read32(&ch,
                       AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_UPDATE_COUNT),
                       &data) == HAL_OK)
  {
    g_dac8562_test_update_count_before = data;
  }

  if (dac8562_set_codes_on_channel(&ch, target_a, target_b) != HAL_OK)
  {
    return fail_test(DAC8562_TEST_ERR_UPDATE_TIMEOUT);
  }
  if (fpga_axil_read32(&ch, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_DATA_A),
                       &data) != HAL_OK)
  {
    return fail_test(DAC8562_TEST_ERR_SPI);
  }
  g_dac8562_test_data_a = data;
  if ((data & 0xFFFFUL) != target_a)
  {
    return fail_test(DAC8562_TEST_ERR_DATA_A);
  }
  if (fpga_axil_read32(&ch, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_DATA_B),
                       &data) != HAL_OK)
  {
    return fail_test(DAC8562_TEST_ERR_SPI);
  }
  g_dac8562_test_data_b = data;
  if ((data & 0xFFFFUL) != target_b)
  {
    return fail_test(DAC8562_TEST_ERR_DATA_B);
  }
  if (read_status(&ch, &data) != HAL_OK)
  {
    return fail_test(DAC8562_TEST_ERR_SPI);
  }
  if ((data & (AC7100B_DAC8562_STATUS_ERROR | DAC8562_IDLE_MASK)) != 0U)
  {
    return fail_test(DAC8562_TEST_ERR_STATUS);
  }
  if (fpga_axil_read32(&ch, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_APPLIED_A),
                       &data) != HAL_OK)
  {
    return fail_test(DAC8562_TEST_ERR_SPI);
  }
  g_dac8562_test_applied_a = data;
  if ((data & 0xFFFFUL) != target_a)
  {
    return fail_test(DAC8562_TEST_ERR_APPLIED_A);
  }
  if (fpga_axil_read32(&ch, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_APPLIED_B),
                       &data) != HAL_OK)
  {
    return fail_test(DAC8562_TEST_ERR_SPI);
  }
  g_dac8562_test_applied_b = data;
  if ((data & 0xFFFFUL) != target_b)
  {
    return fail_test(DAC8562_TEST_ERR_APPLIED_B);
  }
  if (fpga_axil_read32(&ch,
                       AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_UPDATE_COUNT),
                       &data) == HAL_OK)
  {
    g_dac8562_test_update_count = data;
  }
  if (g_dac8562_test_update_count == g_dac8562_test_update_count_before)
  {
    return fail_test(DAC8562_TEST_ERR_UPDATE_COUNT);
  }

  if (dac8562_zero_outputs_on_channel(&ch) != HAL_OK)
  {
    return fail_test(DAC8562_TEST_ERR_ZERO_TIMEOUT);
  }
  if (read_status(&ch, &data) != HAL_OK)
  {
    return fail_test(DAC8562_TEST_ERR_SPI);
  }
  g_dac8562_test_zero_status = data;
  if ((data & (AC7100B_DAC8562_STATUS_ERROR | DAC8562_IDLE_MASK)) != 0U)
  {
    return fail_test(DAC8562_TEST_ERR_STATUS);
  }
  if (fpga_axil_read32(&ch, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_APPLIED_A),
                       &data) != HAL_OK)
  {
    return fail_test(DAC8562_TEST_ERR_SPI);
  }
  g_dac8562_test_zero_a = data;
  if ((data & 0xFFFFUL) != 0U)
  {
    return fail_test(DAC8562_TEST_ERR_ZERO_A);
  }
  if (fpga_axil_read32(&ch, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_APPLIED_B),
                       &data) != HAL_OK)
  {
    return fail_test(DAC8562_TEST_ERR_SPI);
  }
  g_dac8562_test_zero_b = data;
  if ((data & 0xFFFFUL) != 0U)
  {
    return fail_test(DAC8562_TEST_ERR_ZERO_B);
  }
  if (fpga_axil_read32(&ch,
                       AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_UPDATE_COUNT),
                       &data) == HAL_OK)
  {
    g_dac8562_test_update_count = data;
  }

  g_dac8562_test_error = DAC8562_TEST_ERR_NONE;
  g_dac8562_test_result = DAC8562_TEST_PASS;
  return DAC8562_TEST_PASS;
}

dac8562_test_result_t dac8562_closed_loop_test(void)
{
  return dac8562_closed_loop_test_bus(FPGA_AXIL_BUS_SPI2);
}

void dac8562_closed_loop_startup_test_bus(fpga_axil_bus_id_t bus_id)
{
  g_dac8562_test_done = 0U;
  g_dac8562_test_result = (uint32_t)dac8562_closed_loop_test_bus(bus_id);
  g_dac8562_test_done = 0x44414331UL;
}

void dac8562_closed_loop_startup_test(void)
{
  dac8562_closed_loop_startup_test_bus(FPGA_AXIL_BUS_SPI2);
}
