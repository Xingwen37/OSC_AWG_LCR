/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    fpga_spi_loopback.h
  * @brief   SPI2 FPGA framed PRBS/counter stability test helpers.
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

#define FPGA_SPI_LOOPBACK_MAX_LEN       4096U
#define FPGA_SPI_LOOPBACK_FRAME_HDR_LEN 8U
#define FPGA_SPI_LOOPBACK_FRAME_CRC_LEN 4U
#define FPGA_SPI_LOOPBACK_MAX_FRAME_LEN (FPGA_SPI_LOOPBACK_FRAME_HDR_LEN + \
                                         FPGA_SPI_LOOPBACK_MAX_LEN + \
                                         FPGA_SPI_LOOPBACK_FRAME_CRC_LEN)
#define FPGA_SPI_LOOPBACK_SPI_HZ        50000000U
#define FPGA_SPI_LOOPBACK_CS_GPIO_Port  GPIOC
#define FPGA_SPI_LOOPBACK_CS_Pin        GPIO_PIN_1

typedef enum
{
  FPGA_SPI_LOOPBACK_RESULT_IDLE = 0,
  FPGA_SPI_LOOPBACK_RESULT_PASS = 1,
  FPGA_SPI_LOOPBACK_RESULT_FAIL = 2
} fpga_spi_loopback_result_t;

typedef enum
{
  FPGA_SPI_LOOPBACK_PHASE_QUICK = 0,
  FPGA_SPI_LOOPBACK_PHASE_CONFIRM = 1,
  FPGA_SPI_LOOPBACK_PHASE_DONE = 2
} fpga_spi_loopback_phase_t;

extern volatile uint32_t g_fpga_spi_loopback_spi_hz;
extern volatile uint32_t g_fpga_spi_loopback_speed_index;
extern volatile uint32_t g_fpga_spi_loopback_stable_max_hz;
extern volatile uint32_t g_fpga_spi_loopback_first_fail_speed_hz;
extern volatile uint32_t g_fpga_spi_loopback_round_count;
extern volatile uint32_t g_fpga_spi_loopback_pass_count;
extern volatile uint32_t g_fpga_spi_loopback_fail_count;
extern volatile uint32_t g_fpga_spi_loopback_current_len;
extern volatile uint32_t g_fpga_spi_loopback_last_result;
extern volatile uint32_t g_fpga_spi_loopback_last_hal_status;
extern volatile uint32_t g_fpga_spi_loopback_first_mismatch_index;
extern volatile uint32_t g_fpga_spi_loopback_expected;
extern volatile uint32_t g_fpga_spi_loopback_actual;
extern volatile uint32_t g_fpga_spi_loopback_last_mode;
extern volatile uint32_t g_fpga_spi_loopback_last_seq;
extern volatile uint32_t g_fpga_spi_loopback_last_crc_expected;
extern volatile uint32_t g_fpga_spi_loopback_last_crc_actual;
extern volatile uint32_t g_fpga_spi_loopback_phase;
extern volatile uint32_t g_fpga_spi_loopback_confirm_speed_hz;
extern volatile uint8_t g_fpga_spi_loopback_last_tx[FPGA_SPI_LOOPBACK_MAX_LEN];
extern volatile uint8_t g_fpga_spi_loopback_last_rx[FPGA_SPI_LOOPBACK_MAX_LEN];

extern volatile uint32_t g_fpga_spi_loopback_speed_hz[];
extern volatile uint32_t g_fpga_spi_loopback_pass_frames[];
extern volatile uint32_t g_fpga_spi_loopback_fail_frames[];
extern volatile uint32_t g_fpga_spi_loopback_pass_bytes[];
extern volatile uint32_t g_fpga_spi_loopback_fail_bytes[];

void fpga_spi_loopback_init(void);
HAL_StatusTypeDef fpga_spi_loopback_transfer(const uint8_t *tx, uint8_t *rx, uint16_t len);
fpga_spi_loopback_result_t fpga_spi_loopback_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* __FPGA_SPI_LOOPBACK_H__ */
