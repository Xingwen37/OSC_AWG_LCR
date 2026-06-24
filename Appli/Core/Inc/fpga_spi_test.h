#ifndef FPGA_SPI_TEST_H
#define FPGA_SPI_TEST_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>

#ifndef FPGA_SPI_TEST_WORDS
#define FPGA_SPI_TEST_WORDS 256U
#endif

#define FPGA_SPI_TEST_CHANNELS 4U
#define FPGA_SPI_TEST_ALL_MASK 0x0FU
#define FPGA_SPI_TEST_LAST_FRAME_BYTES 80U

typedef enum
{
  FPGA_SPI_TEST_IDLE = 0,
  FPGA_SPI_TEST_RUNNING = 1,
  FPGA_SPI_TEST_PASS = 2,
  FPGA_SPI_TEST_FAIL = 3
} fpga_spi_test_result_t;

typedef enum
{
  FPGA_SPI_TEST_PHASE_IDLE = 0,
  FPGA_SPI_TEST_PHASE_STATUS,
  FPGA_SPI_TEST_PHASE_CORE_ID,
  FPGA_SPI_TEST_PHASE_SCRATCH,
  FPGA_SPI_TEST_PHASE_BRAM_WRITE,
  FPGA_SPI_TEST_PHASE_BRAM_READ,
  FPGA_SPI_TEST_PHASE_BAD_CRC,
  FPGA_SPI_TEST_PHASE_RECOVERY,
  FPGA_SPI_TEST_PHASE_PASS,
  FPGA_SPI_TEST_PHASE_FAIL
} fpga_spi_test_phase_t;

typedef struct
{
  volatile uint32_t phase;
  volatile uint32_t hal_status;
  volatile uint32_t passed_items;
  volatile uint32_t failed_item;
  volatile uint32_t first_mismatch;
  volatile uint32_t expected;
  volatile uint32_t actual;
  volatile uint32_t frames;
  volatile uint32_t bytes;
  volatile uint32_t words_written;
  volatile uint32_t words_read;
  volatile uint32_t response_retries;
  volatile uint32_t baseline_crc_errors;
  volatile uint32_t final_crc_errors;
  volatile uint32_t elapsed_ms;
} fpga_spi_test_channel_result_t;

extern volatile uint32_t g_fpga_spi_test_result;
extern volatile uint32_t g_fpga_spi_test_pass_mask;
extern volatile uint32_t g_fpga_spi_test_fail_mask;
extern volatile uint32_t g_fpga_spi_test_words;
extern volatile uint32_t g_fpga_spi_test_elapsed_ms;
extern volatile uint32_t g_fpga_spi5_forward_probe_sent;
extern volatile uint32_t g_fpga_spi5_forward_probe_ack;
extern volatile uint32_t g_fpga_spi5_pin_diag[4];
extern volatile fpga_spi_test_channel_result_t
    g_fpga_spi_test_channel[FPGA_SPI_TEST_CHANNELS];
extern volatile uint8_t
    g_fpga_spi_test_last_tx[FPGA_SPI_TEST_CHANNELS][FPGA_SPI_TEST_LAST_FRAME_BYTES];
extern volatile uint8_t
    g_fpga_spi_test_last_rx[FPGA_SPI_TEST_CHANNELS][FPGA_SPI_TEST_LAST_FRAME_BYTES];

fpga_spi_test_result_t fpga_spi_test_run(void);
void fpga_spi5_pin_diagnostic(void);

#ifdef __cplusplus
}
#endif

#endif
