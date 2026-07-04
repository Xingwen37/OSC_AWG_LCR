/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    fpga_spi_loopback.h
  * @brief   SPI2/SPI3/SPI4/SPI5 to FPGA AXI full coverage verification.
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __FPGA_SPI_LOOPBACK_H__
#define __FPGA_SPI_LOOPBACK_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "fpga_axil.h"
#include "main.h"
#include <stdint.h>

#define FPGA_SPI_CHANNEL_COUNT          4U
#define FPGA_SPI_LAST_FRAME_BYTES       96U
#define FPGA_SPI_MAX_PROTOCOL_PAYLOAD   64U
#define FPGA_SPI_BAD_LENGTH_PAYLOAD     65U
#define FPGA_SPI_FRAME_HDR_LEN          6U
#define FPGA_SPI_FRAME_CRC_LEN          4U
#define FPGA_SPI_FRAME_ACK_LEN          1U
#define FPGA_SPI_MAX_FRAME_LEN          (FPGA_SPI_BAD_LENGTH_PAYLOAD + FPGA_SPI_FRAME_HDR_LEN + FPGA_SPI_FRAME_CRC_LEN + FPGA_SPI_FRAME_ACK_LEN)

#define FPGA_SPI2_MASK                  (1UL << 0)
#define FPGA_SPI3_MASK                  (1UL << 1)
#define FPGA_SPI4_MASK                  (1UL << 2)
#define FPGA_SPI5_MASK                  (1UL << 3)
#define FPGA_SPI_ALL_CHANNEL_MASK       (FPGA_SPI2_MASK | FPGA_SPI3_MASK | FPGA_SPI4_MASK | FPGA_SPI5_MASK)

#define FPGA_SPI_ITEM_STATUS_SIGNATURE  (1UL << 0)
#define FPGA_SPI_ITEM_BAD_CRC           (1UL << 1)
#define FPGA_SPI_ITEM_BAD_MAGIC         (1UL << 2)
#define FPGA_SPI_ITEM_BAD_LENGTH        (1UL << 3)
#define FPGA_SPI_ITEM_BAD_COMMAND       (1UL << 4)
#define FPGA_SPI_ITEM_PARTIAL_FRAME     (1UL << 5)
#define FPGA_SPI_ITEM_CORE_ID           (1UL << 6)
#define FPGA_SPI_ITEM_READONLY_DECERR   (1UL << 7)
#define FPGA_SPI_ITEM_UNMAPPED_DECERR   (1UL << 8)
#define FPGA_SPI_ITEM_SCRATCH           (1UL << 9)
#define FPGA_SPI_ITEM_WSTRB             (1UL << 10)
#define FPGA_SPI_ITEM_BRAM_BOUNDARY     (1UL << 11)
#define FPGA_SPI_ITEM_BRAM_BULK         (1UL << 12)
#define FPGA_SPI_ITEM_SEQUENCE_WRAP     (1UL << 13)
#define FPGA_SPI_ITEM_FINAL_STATUS      (1UL << 14)
#define FPGA_SPI_ITEM_ALL_MASK          ((1UL << 15) - 1UL)

typedef enum
{
  FPGA_SPI_TEST_IDLE = 0,
  FPGA_SPI_TEST_PASS = 1,
  FPGA_SPI_TEST_FAIL = 2
} fpga_spi_loopback_result_t;

typedef enum
{
  FPGA_SPI_CH_SPI2 = 0,
  FPGA_SPI_CH_SPI3 = 1,
  FPGA_SPI_CH_SPI4 = 2,
  FPGA_SPI_CH_SPI5 = 3
} fpga_spi_channel_index_t;

extern volatile uint32_t g_fpga_spi_hw_sample_count;
extern volatile uint32_t g_fpga_spi_hw_result;
extern volatile uint32_t g_fpga_spi_hw_pass_mask;
extern volatile uint32_t g_fpga_spi_hw_fail_mask;
extern volatile uint32_t g_fpga_spi_hw_required_item_mask;
extern volatile uint32_t g_fpga_spi_hw_baud_prescaler;
extern volatile uint32_t g_fpga_spi_hw_words_total;

extern volatile uint32_t g_fpga_spi_hw_channel_phase[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_hw_channel_hal_status[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_hw_channel_item_pass_mask[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_hw_channel_item_fail_mask[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_hw_channel_first_mismatch_index[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_hw_channel_expected[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_hw_channel_actual[FPGA_SPI_CHANNEL_COUNT];

extern volatile uint32_t g_fpga_spi_hw_frame_count[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_hw_byte_count[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_hw_crc_errors[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_hw_header_errors[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_hw_length_errors[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_hw_last_error[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_hw_expected_crc_errors[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_hw_expected_header_errors[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_hw_expected_length_errors[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_hw_expected_cmd_errors[FPGA_SPI_CHANNEL_COUNT];

extern volatile uint32_t g_fpga_spi_axil_control_reads[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_axil_control_writes[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_axil_words_written[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_axil_words_read[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_axil_bytes_verified[FPGA_SPI_CHANNEL_COUNT];
extern volatile uint32_t g_fpga_spi_axil_response_retries[FPGA_SPI_CHANNEL_COUNT];

extern volatile uint8_t g_fpga_spi_hw_last_tx[FPGA_SPI_CHANNEL_COUNT][FPGA_SPI_LAST_FRAME_BYTES];
extern volatile uint8_t g_fpga_spi_hw_last_rx[FPGA_SPI_CHANNEL_COUNT][FPGA_SPI_LAST_FRAME_BYTES];

extern volatile uint32_t g_fpga_spi_gpdma_test_done;
extern volatile uint32_t g_fpga_spi_gpdma_test_result;
extern volatile uint32_t g_fpga_spi_gpdma_test_pass_mask;
extern volatile uint32_t g_fpga_spi_gpdma_test_fail_mask;

extern volatile uint8_t g_ad9288_capture_samples[4096];
extern volatile uint32_t g_ad9288_capture_count;
extern volatile uint32_t g_ad9288_capture_seq;
extern volatile int32_t g_ad9288_min;
extern volatile int32_t g_ad9288_max;
extern volatile int32_t g_ad9288_mean;
extern volatile uint32_t g_ad9288_range;
extern volatile uint32_t g_ad9288_zero_crossings;
extern volatile uint32_t g_ad9288_pass_count;
extern volatile uint32_t g_ad9288_fail_count;
extern volatile uint32_t g_ad9288_last_result;
extern volatile uint32_t g_ad9288_last_error;
extern volatile uint32_t g_ad9288_last_status;
extern volatile uint32_t g_ad9288_last_capture_status;
extern volatile uint32_t g_ad9288_last_id;
extern volatile uint32_t g_ad9288_last_version;
extern volatile uint32_t g_ad9288_last_capability;
extern volatile uint32_t g_ad9288_last_frontend;
extern volatile uint32_t g_ad9288_last_sample_count;
extern volatile uint32_t g_ad9288_last_drop_count;
extern volatile uint32_t g_ad9288_last_overflow_count;
extern volatile uint32_t g_ad9288_last_hw_last;
extern volatile uint32_t g_ad9288_last_hw_minmax;
extern volatile uint32_t g_ad9288_last_capture_format;
extern volatile uint32_t g_ad9288_last_irq_pending;
extern volatile uint32_t g_ad9288_last_irq_vector;
extern volatile uint32_t g_ad9288_last_error_code;
extern volatile uint32_t g_ad9288_last_error_info;
extern volatile uint32_t g_ad9288_last_hal_status;
extern volatile uint32_t g_ad9288_last_word_index;
extern volatile uint32_t g_ad9288_flat_run_max;
extern volatile uint32_t g_ad9288_saturation_count;

extern volatile uint8_t g_ad9288_b_capture_samples[4096];
extern volatile uint32_t g_ad9288_b_capture_count;
extern volatile uint32_t g_ad9288_b_capture_seq;
extern volatile int32_t g_ad9288_b_min;
extern volatile int32_t g_ad9288_b_max;
extern volatile int32_t g_ad9288_b_mean;
extern volatile uint32_t g_ad9288_b_range;
extern volatile uint32_t g_ad9288_b_zero_crossings;
extern volatile uint32_t g_ad9288_b_pass_count;
extern volatile uint32_t g_ad9288_b_fail_count;
extern volatile uint32_t g_ad9288_b_last_result;
extern volatile uint32_t g_ad9288_b_last_error;
extern volatile uint32_t g_ad9288_b_last_status;
extern volatile uint32_t g_ad9288_b_last_capture_status;
extern volatile uint32_t g_ad9288_b_last_id;
extern volatile uint32_t g_ad9288_b_last_version;
extern volatile uint32_t g_ad9288_b_last_capability;
extern volatile uint32_t g_ad9288_b_last_frontend;
extern volatile uint32_t g_ad9288_b_last_sample_count;
extern volatile uint32_t g_ad9288_b_last_drop_count;
extern volatile uint32_t g_ad9288_b_last_overflow_count;
extern volatile uint32_t g_ad9288_b_last_hw_last;
extern volatile uint32_t g_ad9288_b_last_hw_minmax;
extern volatile uint32_t g_ad9288_b_last_capture_format;
extern volatile uint32_t g_ad9288_b_last_irq_pending;
extern volatile uint32_t g_ad9288_b_last_irq_vector;
extern volatile uint32_t g_ad9288_b_last_error_code;
extern volatile uint32_t g_ad9288_b_last_error_info;
extern volatile uint32_t g_ad9288_b_last_hal_status;
extern volatile uint32_t g_ad9288_b_last_word_index;
extern volatile uint32_t g_ad9288_b_flat_run_max;
extern volatile uint32_t g_ad9288_b_saturation_count;

void fpga_spi_loopback_init_bus(fpga_axil_bus_id_t channel_a_bus,
                                fpga_axil_bus_id_t channel_b_bus);
void fpga_spi_loopback_init(void);
fpga_spi_loopback_result_t fpga_spi_loopback_selftest_bus(fpga_axil_bus_id_t channel_a_bus,
                                                          fpga_axil_bus_id_t channel_b_bus);
fpga_spi_loopback_result_t fpga_spi_loopback_selftest(void);
void fpga_spi_gpdma_startup_test_bus(fpga_axil_bus_id_t channel_a_bus,
                                     fpga_axil_bus_id_t channel_b_bus);
void fpga_spi_gpdma_startup_test(void);

#ifdef __cplusplus
}
#endif

#endif /* __FPGA_SPI_LOOPBACK_H__ */
