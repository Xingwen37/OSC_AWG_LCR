/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    fpga_fft.h
  * @brief   Business-level FPGA FFT register flow over AXI-Lite SPI.
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __FPGA_FFT_H__
#define __FPGA_FFT_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "fpga_axil.h"
#include <stdint.h>

typedef enum
{
  FPGA_FFT_INPUT_ADC_A = 0,
  FPGA_FFT_INPUT_ADC_B = 1
} fpga_fft_input_t;

typedef struct
{
  uint32_t status;
  uint32_t config;
  uint16_t peak_bin;
  uint32_t peak_power;
  uint32_t frame_count;
} fpga_fft_result_t;

HAL_StatusTypeDef fpga_ui_fft_clear(fpga_axil_channel_t *fpga,
                                    fpga_fft_input_t input);
HAL_StatusTypeDef fpga_ui_fft_run_ex(fpga_axil_channel_t *fpga,
                                     fpga_fft_input_t input,
                                     uint32_t timeout_ms,
                                     fpga_fft_result_t *result);
HAL_StatusTypeDef fpga_ui_fft_run(fpga_axil_channel_t *fpga,
                                  uint8_t input_sel,
                                  uint32_t timeout_ms,
                                  uint16_t *peak_bin,
                                  uint32_t *peak_power,
                                  uint32_t *frame_count);
HAL_StatusTypeDef fpga_ui_fft_read_power(fpga_axil_channel_t *fpga,
                                         uint16_t bin,
                                         uint32_t *power);
HAL_StatusTypeDef fpga_ui_fft_read_spectrum(fpga_axil_channel_t *fpga,
                                            uint16_t start_bin,
                                            uint16_t count,
                                            uint32_t *powers);

#ifdef __cplusplus
}
#endif

#endif /* __FPGA_FFT_H__ */
