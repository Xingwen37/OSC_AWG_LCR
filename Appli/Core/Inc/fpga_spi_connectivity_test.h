/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    fpga_spi_connectivity_test.h
  * @brief   Retained SPI2/SPI3/SPI4/SPI5 FPGA AXI connectivity firmware test.
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __FPGA_SPI_CONNECTIVITY_TEST_H__
#define __FPGA_SPI_CONNECTIVITY_TEST_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>

#define FPGA_SPI_CONN_CHANNEL_COUNT          4U
#define FPGA_SPI_CONN_LAST_FRAME_BYTES       96U
#define FPGA_SPI_CONN_MAX_PROTOCOL_PAYLOAD   64U
#define FPGA_SPI_CONN_BAD_LENGTH_PAYLOAD     65U
#define FPGA_SPI_CONN_FRAME_HDR_LEN          6U
#define FPGA_SPI_CONN_FRAME_CRC_LEN          4U
#define FPGA_SPI_CONN_FRAME_ACK_LEN          1U
#define FPGA_SPI_CONN_MAX_FRAME_LEN          (FPGA_SPI_CONN_BAD_LENGTH_PAYLOAD + FPGA_SPI_CONN_FRAME_HDR_LEN + FPGA_SPI_CONN_FRAME_CRC_LEN + FPGA_SPI_CONN_FRAME_ACK_LEN)

#define FPGA_SPI_CONN2_MASK                  (1UL << 0)
#define FPGA_SPI_CONN3_MASK                  (1UL << 1)
#define FPGA_SPI_CONN4_MASK                  (1UL << 2)
#define FPGA_SPI_CONN5_MASK                  (1UL << 3)
#define FPGA_SPI_CONN_ALL_CHANNEL_MASK       (FPGA_SPI_CONN2_MASK | FPGA_SPI_CONN3_MASK | FPGA_SPI_CONN4_MASK | FPGA_SPI_CONN5_MASK)

#define FPGA_SPI_CONN_ITEM_STATUS_SIGNATURE  (1UL << 0)
#define FPGA_SPI_CONN_ITEM_BAD_CRC           (1UL << 1)
#define FPGA_SPI_CONN_ITEM_BAD_MAGIC         (1UL << 2)
#define FPGA_SPI_CONN_ITEM_BAD_LENGTH        (1UL << 3)
#define FPGA_SPI_CONN_ITEM_BAD_COMMAND       (1UL << 4)
#define FPGA_SPI_CONN_ITEM_PARTIAL_FRAME     (1UL << 5)
#define FPGA_SPI_CONN_ITEM_CORE_ID           (1UL << 6)
#define FPGA_SPI_CONN_ITEM_READONLY_DECERR   (1UL << 7)
#define FPGA_SPI_CONN_ITEM_UNMAPPED_DECERR   (1UL << 8)
#define FPGA_SPI_CONN_ITEM_SCRATCH           (1UL << 9)
#define FPGA_SPI_CONN_ITEM_WSTRB             (1UL << 10)
#define FPGA_SPI_CONN_ITEM_BRAM_BOUNDARY     (1UL << 11)
#define FPGA_SPI_CONN_ITEM_BRAM_BULK         (1UL << 12)
#define FPGA_SPI_CONN_ITEM_SEQUENCE_WRAP     (1UL << 13)
#define FPGA_SPI_CONN_ITEM_FINAL_STATUS      (1UL << 14)
#define FPGA_SPI_CONN_ITEM_ALL_MASK          ((1UL << 15) - 1UL)

typedef enum
{
  FPGA_SPI_CONN_TEST_IDLE = 0,
  FPGA_SPI_CONN_TEST_PASS = 1,
  FPGA_SPI_CONN_TEST_FAIL = 2
} fpga_spi_connectivity_result_t;

typedef enum
{
  FPGA_SPI_CONN_CH_SPI2 = 0,
  FPGA_SPI_CONN_CH_SPI3 = 1,
  FPGA_SPI_CONN_CH_SPI4 = 2,
  FPGA_SPI_CONN_CH_SPI5 = 3
} fpga_spi_conn_channel_index_t;

extern volatile uint32_t g_fpga_spi_conn_sample_count;
extern volatile uint32_t g_fpga_spi_conn_result;
extern volatile uint32_t g_fpga_spi_conn_pass_mask;
extern volatile uint32_t g_fpga_spi_conn_fail_mask;
extern volatile uint32_t g_fpga_spi_conn_required_item_mask;
extern volatile uint32_t g_fpga_spi_conn_baud_prescaler;
extern volatile uint32_t g_fpga_spi_conn_words_total;

extern volatile uint32_t g_fpga_spi_conn_channel_phase[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_channel_hal_status[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_channel_item_pass_mask[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_channel_item_fail_mask[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_channel_first_mismatch_index[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_channel_expected[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_channel_actual[FPGA_SPI_CONN_CHANNEL_COUNT];

extern volatile uint32_t g_fpga_spi_conn_frame_count[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_byte_count[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_crc_errors[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_header_errors[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_length_errors[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_last_error[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_expected_crc_errors[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_expected_header_errors[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_expected_length_errors[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_expected_cmd_errors[FPGA_SPI_CONN_CHANNEL_COUNT];

extern volatile uint32_t g_fpga_spi_conn_axil_control_reads[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_axil_control_writes[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_axil_words_written[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_axil_words_read[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_axil_bytes_verified[FPGA_SPI_CONN_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_conn_axil_response_retries[FPGA_SPI_CONN_CHANNEL_COUNT];

extern volatile uint8_t g_fpga_spi_conn_last_tx[FPGA_SPI_CONN_CHANNEL_COUNT][FPGA_SPI_CONN_LAST_FRAME_BYTES];
extern volatile uint8_t g_fpga_spi_conn_last_rx[FPGA_SPI_CONN_CHANNEL_COUNT][FPGA_SPI_CONN_LAST_FRAME_BYTES];

void fpga_spi_connectivity_init(void);
fpga_spi_connectivity_result_t fpga_spi_connectivity_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* __FPGA_SPI_CONNECTIVITY_TEST_H__ */
