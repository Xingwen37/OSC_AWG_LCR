/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    fpga_fft.c
  * @brief   Business-level FPGA FFT register flow over AXI-Lite SPI.
  ******************************************************************************
  */
/* USER CODE END Header */

#include "fpga_fft.h"

#include "ac7100b_ad_da_regs.h"
#include <stddef.h>

#define FPGA_FFT_DEFAULT_TIMEOUT_MS 1000UL

static uint32_t fft_control_value(fpga_fft_input_t input, uint32_t bits)
{
  return AC7100B_FFT_CONTROL_VALUE(input == FPGA_FFT_INPUT_ADC_B, bits);
}

static HAL_StatusTypeDef fft_write32(fpga_axil_channel_t *fpga,
                                     uint32_t offset,
                                     uint32_t value)
{
  return fpga_axil_write32(fpga, AC7100B_AD_DA_ADDR(offset), value, 0x0FU);
}

static HAL_StatusTypeDef fft_read32(fpga_axil_channel_t *fpga,
                                    uint32_t offset,
                                    uint32_t *value)
{
  return fpga_axil_read32(fpga, AC7100B_AD_DA_ADDR(offset), value);
}

static HAL_StatusTypeDef fft_poll_done(fpga_axil_channel_t *fpga,
                                       uint32_t timeout_ms,
                                       uint32_t *status)
{
  uint32_t start_tick;
  uint32_t current_status = 0UL;

  if ((fpga == NULL) || (status == NULL))
  {
    return HAL_ERROR;
  }

  if (timeout_ms == 0UL)
  {
    timeout_ms = FPGA_FFT_DEFAULT_TIMEOUT_MS;
  }

  start_tick = HAL_GetTick();
  do
  {
    if (fft_read32(fpga, AC7100B_AD_DA_REG_FFT_STATUS, &current_status) != HAL_OK)
    {
      return HAL_ERROR;
    }
    if (AC7100B_FFT_STATUS_IS_DONE(current_status))
    {
      *status = current_status;
      return AC7100B_FFT_STATUS_HAS_OVERFLOW(current_status) ? HAL_ERROR : HAL_OK;
    }
  } while ((HAL_GetTick() - start_tick) < timeout_ms);

  *status = current_status;
  return HAL_TIMEOUT;
}

HAL_StatusTypeDef fpga_ui_fft_clear(fpga_axil_channel_t *fpga,
                                    fpga_fft_input_t input)
{
  if (fpga == NULL)
  {
    return HAL_ERROR;
  }

  if (fft_write32(fpga, AC7100B_AD_DA_REG_FFT_CONTROL,
                  fft_control_value(input, AC7100B_FFT_CONTROL_CLEAR)) != HAL_OK)
  {
    return HAL_ERROR;
  }

  return fft_write32(fpga, AC7100B_AD_DA_REG_FFT_CONTROL,
                     fft_control_value(input, AC7100B_FFT_CONTROL_ENABLE));
}

HAL_StatusTypeDef fpga_ui_fft_run_ex(fpga_axil_channel_t *fpga,
                                     fpga_fft_input_t input,
                                     uint32_t timeout_ms,
                                     fpga_fft_result_t *result)
{
  uint32_t status = 0UL;
  uint32_t config = 0UL;
  uint32_t peak_bin = 0UL;
  uint32_t peak_power = 0UL;
  uint32_t frame_count = 0UL;

  if (fpga == NULL)
  {
    return HAL_ERROR;
  }

  if (fpga_ui_fft_clear(fpga, input) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (fft_write32(fpga, AC7100B_AD_DA_REG_FFT_CONTROL,
                  fft_control_value(input,
                                    AC7100B_FFT_CONTROL_ENABLE |
                                    AC7100B_FFT_CONTROL_START)) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (fft_poll_done(fpga, timeout_ms, &status) != HAL_OK)
  {
    if (result != NULL)
    {
      result->status = status;
    }
    return AC7100B_FFT_STATUS_HAS_OVERFLOW(status) ? HAL_ERROR : HAL_TIMEOUT;
  }

  if (fft_read32(fpga, AC7100B_AD_DA_REG_FFT_CONFIG, &config) != HAL_OK ||
      fft_read32(fpga, AC7100B_AD_DA_REG_FFT_PEAK_BIN, &peak_bin) != HAL_OK ||
      fft_read32(fpga, AC7100B_AD_DA_REG_FFT_PEAK_POWER, &peak_power) != HAL_OK ||
      fft_read32(fpga, AC7100B_AD_DA_REG_FFT_FRAME_COUNT, &frame_count) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if ((config & (AC7100B_FFT_CONFIG_NFFT_LOG2_MASK |
                 AC7100B_FFT_CONFIG_WINDOW_MASK |
                 AC7100B_FFT_CONFIG_FORMAT_MASK)) != AC7100B_FFT_CONFIG_EXPECTED)
  {
    return HAL_ERROR;
  }

  if (result != NULL)
  {
    result->status = status;
    result->config = config;
    result->peak_bin = (uint16_t)(peak_bin & AC7100B_FFT_BIN_MASK);
    result->peak_power = peak_power;
    result->frame_count = frame_count;
  }

  return HAL_OK;
}

HAL_StatusTypeDef fpga_ui_fft_run(fpga_axil_channel_t *fpga,
                                  uint8_t input_sel,
                                  uint32_t timeout_ms,
                                  uint16_t *peak_bin,
                                  uint32_t *peak_power,
                                  uint32_t *frame_count)
{
  fpga_fft_result_t result;
  fpga_fft_input_t input = input_sel == 0U ? FPGA_FFT_INPUT_ADC_A :
                                            FPGA_FFT_INPUT_ADC_B;

  if (fpga_ui_fft_run_ex(fpga, input, timeout_ms, &result) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (peak_bin != NULL)
  {
    *peak_bin = result.peak_bin;
  }
  if (peak_power != NULL)
  {
    *peak_power = result.peak_power;
  }
  if (frame_count != NULL)
  {
    *frame_count = result.frame_count;
  }

  return HAL_OK;
}

HAL_StatusTypeDef fpga_ui_fft_read_power(fpga_axil_channel_t *fpga,
                                         uint16_t bin,
                                         uint32_t *power)
{
  uint32_t ignored = 0UL;

  if ((fpga == NULL) || (power == NULL) ||
      (((uint32_t)bin & ~AC7100B_FFT_BIN_MASK) != 0UL))
  {
    return HAL_ERROR;
  }

  if (fft_write32(fpga, AC7100B_AD_DA_REG_FFT_READ_ADDRESS, (uint32_t)bin) != HAL_OK ||
      fft_read32(fpga, AC7100B_AD_DA_REG_FFT_READ_POWER, &ignored) != HAL_OK ||
      fft_read32(fpga, AC7100B_AD_DA_REG_FFT_READ_POWER, power) != HAL_OK)
  {
    return HAL_ERROR;
  }

  return HAL_OK;
}

HAL_StatusTypeDef fpga_ui_fft_read_spectrum(fpga_axil_channel_t *fpga,
                                            uint16_t start_bin,
                                            uint16_t count,
                                            uint32_t *powers)
{
  if ((fpga == NULL) || (powers == NULL) || (count == 0U) ||
      (((uint32_t)start_bin + (uint32_t)count) > AC7100B_FFT_POINTS))
  {
    return HAL_ERROR;
  }

  for (uint16_t i = 0U; i < count; i++)
  {
    if (fpga_ui_fft_read_power(fpga, (uint16_t)(start_bin + i), &powers[i]) != HAL_OK)
    {
      return HAL_ERROR;
    }
  }

  return HAL_OK;
}
