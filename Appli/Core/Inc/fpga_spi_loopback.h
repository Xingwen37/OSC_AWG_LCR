/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    fpga_spi_loopback.h
 * @brief   Software SPI4 GPIO diagnostic against FPGA fixed-response slave.
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __FPGA_SPI_LOOPBACK_H__
#define __FPGA_SPI_LOOPBACK_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>

#define FPGA_SPI4_SW_FRAME_LEN 4U

typedef enum
{
  FPGA_SPI_TEST_IDLE = 0,
  FPGA_SPI_TEST_PASS = 1,
  FPGA_SPI_TEST_FAIL = 2
} fpga_spi_loopback_result_t;

extern volatile uint32_t g_fpga_spi4_sw_sample_count;
extern volatile uint32_t g_fpga_spi4_sw_result;
extern volatile uint32_t g_fpga_spi4_sw_mismatch_mask;
extern volatile uint32_t g_fpga_spi4_sw_delay_cycles;
extern volatile uint8_t g_fpga_spi4_sw_tx[FPGA_SPI4_SW_FRAME_LEN];
extern volatile uint8_t g_fpga_spi4_sw_rx[FPGA_SPI4_SW_FRAME_LEN];

void fpga_spi_loopback_init(void);
fpga_spi_loopback_result_t fpga_spi_loopback_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* __FPGA_SPI_LOOPBACK_H__ */
