/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    fpga_spi_loopback.c
  * @brief   SPI2/SPI3/SPI4/SPI5 to FPGA AXI full coverage verification.
  ******************************************************************************
  */
/* USER CODE END Header */

#include "fpga_spi_loopback.h"

#include "gpio.h"
#include "gpdma.h"
#include "spi.h"
#include <stddef.h>

#define SPI_MAGIC0              0xA5U
#define SPI_MAGIC1              0x5AU
#define SPI_CMD_READ_STATUS     0x04U
#define SPI_CMD_READ_MAILBOX    0x20U
#define SPI_CMD_AXIL_WRITE      0x30U
#define SPI_CMD_AXIL_READ       0x31U
#define SPI_CMD_UNSUPPORTED     0x7FU
#define SPI_ACK_OK              0x5EU
#define SPI_ACK_ERR             0xE1U
#define SPI_ERR_CMD             0x04U
#define SPI_TIMEOUT_MS          1000U
#define SPI_STATUS_LEN          32U
#define SPI_AXIL_RSP_LEN        12U
#define SPI_RSP_MARKER          0x53U
#define FPGA_SPI_DIAG_MODE      0U
#define FPGA_SPI_USE_GPDMA      1U
#define FPGA_SPI_DIAG_BYTES     4U

#define CORE_ID_ADDR            0x00000000UL
#define CORE_SCRATCH_ADDR       0x0000000CUL
#define CORE_ID_VALUE           0x41584954UL
#define DATA_BASE_ADDR          0x01000000UL
#define DATA_LAST_ADDR          0x0101FFFCUL
#define UNMAPPED_ADDR           0x00800000UL
#define DATA_TEST_WORDS         8192UL
#define RESPONSE_RETRY_LIMIT    100U
#define AXI_RESP_OKAY           0U
#define AXI_RESP_DECERR         3U

typedef enum
{
  TEST_PHASE_IDLE = 0,
  TEST_PHASE_STATUS_BASELINE,
  TEST_PHASE_BAD_CRC,
  TEST_PHASE_BAD_MAGIC,
  TEST_PHASE_BAD_LENGTH,
  TEST_PHASE_BAD_COMMAND,
  TEST_PHASE_PARTIAL_FRAME,
  TEST_PHASE_CORE_ID,
  TEST_PHASE_READONLY_DECERR,
  TEST_PHASE_UNMAPPED_DECERR,
  TEST_PHASE_SCRATCH,
  TEST_PHASE_WSTRB,
  TEST_PHASE_BOUNDARY,
  TEST_PHASE_BRAM_WRITE,
  TEST_PHASE_BRAM_READ,
  TEST_PHASE_FINAL_STATUS,
  TEST_PHASE_PASS,
  TEST_PHASE_FAIL
} fpga_spi_test_phase_t;

typedef struct
{
  uint32_t index;
  SPI_HandleTypeDef *hspi;
  GPIO_TypeDef *cs_port;
  uint16_t cs_pin;
  uint32_t mask;
  uint32_t salt;
  uint8_t seq;
  uint8_t pending_seq;
  uint8_t pending_cmd;
  uint32_t pending_address;
  uint32_t response_retries;
  uint8_t sequence_wrapped;
  uint32_t baseline_crc;
  uint32_t baseline_header;
  uint32_t baseline_length;
} fpga_spi_channel_t;

typedef struct
{
  uint8_t bad_magic;
  uint8_t bad_crc;
  uint16_t wire_length;
} fpga_spi_frame_options_t;

volatile uint32_t g_fpga_spi_hw_sample_count;
volatile uint32_t g_fpga_spi_hw_result;
volatile uint32_t g_fpga_spi_hw_pass_mask;
volatile uint32_t g_fpga_spi_hw_fail_mask;
volatile uint32_t g_fpga_spi_hw_required_item_mask = FPGA_SPI_ITEM_ALL_MASK;
volatile uint32_t g_fpga_spi_hw_baud_prescaler;
volatile uint32_t g_fpga_spi_hw_words_total = DATA_TEST_WORDS;

volatile uint32_t g_fpga_spi_hw_channel_phase[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_hw_channel_hal_status[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_hw_channel_item_pass_mask[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_hw_channel_item_fail_mask[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_hw_channel_first_mismatch_index[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_hw_channel_expected[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_hw_channel_actual[FPGA_SPI_CHANNEL_COUNT];

volatile uint32_t g_fpga_spi_hw_frame_count[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_hw_byte_count[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_hw_crc_errors[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_hw_header_errors[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_hw_length_errors[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_hw_last_error[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_hw_expected_crc_errors[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_hw_expected_header_errors[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_hw_expected_length_errors[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_hw_expected_cmd_errors[FPGA_SPI_CHANNEL_COUNT];

volatile uint32_t g_fpga_spi_axil_control_reads[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_axil_control_writes[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_axil_words_written[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_axil_words_read[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_axil_bytes_verified[FPGA_SPI_CHANNEL_COUNT];
volatile uint32_t g_fpga_spi_axil_response_retries[FPGA_SPI_CHANNEL_COUNT];

volatile uint8_t g_fpga_spi_hw_last_tx[FPGA_SPI_CHANNEL_COUNT][FPGA_SPI_LAST_FRAME_BYTES];
volatile uint8_t g_fpga_spi_hw_last_rx[FPGA_SPI_CHANNEL_COUNT][FPGA_SPI_LAST_FRAME_BYTES];
volatile uint8_t g_fpga_spi_diag_expected[FPGA_SPI_CHANNEL_COUNT][FPGA_SPI_DIAG_BYTES];

static uint8_t s_tx_frame[FPGA_SPI_MAX_FRAME_LEN] GPDMA_BUFFER;
static uint8_t s_rx_frame[FPGA_SPI_MAX_FRAME_LEN] GPDMA_BUFFER;

volatile uint32_t g_fpga_spi_gpdma_test_done GPDMA_BUFFER;
volatile uint32_t g_fpga_spi_gpdma_test_result GPDMA_BUFFER;
volatile uint32_t g_fpga_spi_gpdma_test_pass_mask GPDMA_BUFFER;
volatile uint32_t g_fpga_spi_gpdma_test_fail_mask GPDMA_BUFFER;

static HAL_StatusTypeDef spi_transfer_dma(SPI_HandleTypeDef *hspi,
                                          uint8_t *tx,
                                          uint8_t *rx,
                                          uint16_t length)
{
#if FPGA_SPI_USE_GPDMA
  uint32_t start;
  HAL_StatusTypeDef status;

  gpdma_prepare_tx_buffer(tx, length);
  gpdma_prepare_rx_buffer(rx, length);

  status = HAL_SPI_TransmitReceive_DMA(hspi, tx, rx, length);
  if (status != HAL_OK)
  {
    return status;
  }

  start = HAL_GetTick();
  while (HAL_SPI_GetState(hspi) != HAL_SPI_STATE_READY)
  {
    if ((HAL_GetTick() - start) >= SPI_TIMEOUT_MS)
    {
      (void)HAL_SPI_Abort(hspi);
      return HAL_TIMEOUT;
    }
  }

  gpdma_complete_rx_buffer(rx, length);
  return (HAL_SPI_GetError(hspi) == HAL_SPI_ERROR_NONE) ? HAL_OK : HAL_ERROR;
#else
  return HAL_SPI_TransmitReceive(hspi, tx, rx, length, SPI_TIMEOUT_MS);
#endif
}

static void cs_high(const fpga_spi_channel_t *ch)
{
  HAL_GPIO_WritePin(ch->cs_port, ch->cs_pin, GPIO_PIN_SET);
}

static void cs_low(const fpga_spi_channel_t *ch)
{
  HAL_GPIO_WritePin(ch->cs_port, ch->cs_pin, GPIO_PIN_RESET);
}

static uint32_t crc32_update(uint32_t crc, uint8_t data)
{
  crc ^= data;
  for (uint32_t i = 0U; i < 8U; ++i)
  {
    crc = ((crc & 1U) != 0U) ? ((crc >> 1) ^ 0xEDB88320UL) : (crc >> 1);
  }
  return crc;
}

static uint32_t load_le32(const uint8_t *p)
{
  return ((uint32_t)p[0]) | ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void store_le32(uint8_t *p, uint32_t value)
{
  p[0] = (uint8_t)value;
  p[1] = (uint8_t)(value >> 8);
  p[2] = (uint8_t)(value >> 16);
  p[3] = (uint8_t)(value >> 24);
}

static uint32_t data_pattern(uint32_t index, uint32_t salt)
{
  uint32_t x = index ^ salt ^ 0xA5A55A5AUL;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return x;
}

static void set_phase(const fpga_spi_channel_t *ch, fpga_spi_test_phase_t phase)
{
  g_fpga_spi_hw_channel_phase[ch->index] = (uint32_t)phase;
}

static void record_item_pass(const fpga_spi_channel_t *ch, uint32_t item)
{
  g_fpga_spi_hw_channel_item_pass_mask[ch->index] |= item;
}

static fpga_spi_loopback_result_t fail_channel(const fpga_spi_channel_t *ch,
                                               uint32_t item,
                                               uint32_t index,
                                               uint32_t expected,
                                               uint32_t actual)
{
  if (g_fpga_spi_hw_channel_first_mismatch_index[ch->index] == 0xFFFFFFFFUL)
  {
    g_fpga_spi_hw_channel_first_mismatch_index[ch->index] = index;
    g_fpga_spi_hw_channel_expected[ch->index] = expected;
    g_fpga_spi_hw_channel_actual[ch->index] = actual;
  }
  g_fpga_spi_hw_channel_item_fail_mask[ch->index] |= item;
  set_phase(ch, TEST_PHASE_FAIL);
  return FPGA_SPI_TEST_FAIL;
}

static uint8_t next_seq(fpga_spi_channel_t *ch)
{
  uint8_t seq = ch->seq;
  if (ch->seq == 0xFFU)
  {
    ch->sequence_wrapped = 1U;
  }
  ch->seq = (uint8_t)(ch->seq + 1U);
  return seq;
}

static void clear_channel_state(const fpga_spi_channel_t *ch)
{
  g_fpga_spi_hw_channel_phase[ch->index] = TEST_PHASE_IDLE;
  g_fpga_spi_hw_channel_hal_status[ch->index] = HAL_OK;
  g_fpga_spi_hw_channel_item_pass_mask[ch->index] = 0U;
  g_fpga_spi_hw_channel_item_fail_mask[ch->index] = 0U;
  g_fpga_spi_hw_channel_first_mismatch_index[ch->index] = 0xFFFFFFFFUL;
  g_fpga_spi_hw_channel_expected[ch->index] = 0U;
  g_fpga_spi_hw_channel_actual[ch->index] = 0U;
  g_fpga_spi_hw_frame_count[ch->index] = 0U;
  g_fpga_spi_hw_byte_count[ch->index] = 0U;
  g_fpga_spi_hw_crc_errors[ch->index] = 0U;
  g_fpga_spi_hw_header_errors[ch->index] = 0U;
  g_fpga_spi_hw_length_errors[ch->index] = 0U;
  g_fpga_spi_hw_last_error[ch->index] = 0U;
  g_fpga_spi_hw_expected_crc_errors[ch->index] = 0U;
  g_fpga_spi_hw_expected_header_errors[ch->index] = 0U;
  g_fpga_spi_hw_expected_length_errors[ch->index] = 0U;
  g_fpga_spi_hw_expected_cmd_errors[ch->index] = 0U;
  g_fpga_spi_axil_control_reads[ch->index] = 0U;
  g_fpga_spi_axil_control_writes[ch->index] = 0U;
  g_fpga_spi_axil_words_written[ch->index] = 0U;
  g_fpga_spi_axil_words_read[ch->index] = 0U;
  g_fpga_spi_axil_bytes_verified[ch->index] = 0U;
  g_fpga_spi_axil_response_retries[ch->index] = 0U;

  for (uint32_t i = 0U; i < FPGA_SPI_LAST_FRAME_BYTES; ++i)
  {
    g_fpga_spi_hw_last_tx[ch->index][i] = 0U;
    g_fpga_spi_hw_last_rx[ch->index][i] = 0U;
  }
}

static HAL_StatusTypeDef transfer_frame_ex(fpga_spi_channel_t *ch,
                                           uint8_t command,
                                           uint8_t seq,
                                           const uint8_t *payload,
                                           uint16_t length,
                                           const fpga_spi_frame_options_t *options,
                                           uint8_t *ack)
{
  uint16_t frame_len;
  uint16_t wire_length = length;
  uint32_t crc = 0xFFFFFFFFUL;
  HAL_StatusTypeDef status;

  if (options != NULL)
  {
    wire_length = options->wire_length;
  }
  if ((length > FPGA_SPI_BAD_LENGTH_PAYLOAD) ||
      (wire_length > FPGA_SPI_BAD_LENGTH_PAYLOAD) ||
      ((uint32_t)length + FPGA_SPI_FRAME_HDR_LEN + FPGA_SPI_FRAME_CRC_LEN + FPGA_SPI_FRAME_ACK_LEN > FPGA_SPI_MAX_FRAME_LEN))
  {
    return HAL_ERROR;
  }

  frame_len = (uint16_t)(FPGA_SPI_FRAME_HDR_LEN + length +
                         FPGA_SPI_FRAME_CRC_LEN + FPGA_SPI_FRAME_ACK_LEN);
  for (uint16_t i = 0U; i < frame_len; ++i)
  {
    s_tx_frame[i] = 0U;
    s_rx_frame[i] = 0U;
  }

  s_tx_frame[0] = ((options != NULL) && (options->bad_magic != 0U)) ? 0x00U : SPI_MAGIC0;
  s_tx_frame[1] = SPI_MAGIC1;
  s_tx_frame[2] = command;
  s_tx_frame[3] = seq;
  s_tx_frame[4] = (uint8_t)wire_length;
  s_tx_frame[5] = (uint8_t)(wire_length >> 8);
  crc = crc32_update(crc, command);
  crc = crc32_update(crc, seq);
  crc = crc32_update(crc, (uint8_t)wire_length);
  crc = crc32_update(crc, (uint8_t)(wire_length >> 8));

  for (uint16_t i = 0U; i < length; ++i)
  {
    uint8_t value = (payload != NULL) ? payload[i] : 0U;
    s_tx_frame[FPGA_SPI_FRAME_HDR_LEN + i] = value;
    crc = crc32_update(crc, value);
  }

  crc = ~crc;
  store_le32(&s_tx_frame[FPGA_SPI_FRAME_HDR_LEN + length], crc);
  if ((options != NULL) && (options->bad_crc != 0U))
  {
    s_tx_frame[FPGA_SPI_FRAME_HDR_LEN + length] ^= 0x01U;
  }

  cs_low(ch);
  status = spi_transfer_dma(ch->hspi, s_tx_frame, s_rx_frame, frame_len);
  cs_high(ch);
  g_fpga_spi_hw_channel_hal_status[ch->index] = (uint32_t)status;

  for (uint32_t i = 0U; i < FPGA_SPI_LAST_FRAME_BYTES; ++i)
  {
    g_fpga_spi_hw_last_tx[ch->index][i] = (i < frame_len) ? s_tx_frame[i] : 0U;
    g_fpga_spi_hw_last_rx[ch->index][i] = (i < frame_len) ? s_rx_frame[i] : 0U;
  }

  if (status != HAL_OK)
  {
    return status;
  }

  *ack = s_rx_frame[frame_len - 1U];
  g_fpga_spi_hw_channel_actual[ch->index] = *ack;
  return status;
}

static HAL_StatusTypeDef transfer_frame(fpga_spi_channel_t *ch,
                                         uint8_t command,
                                         uint8_t seq,
                                         const uint8_t *payload,
                                         uint16_t length)
{
  uint8_t ack = 0U;
  HAL_StatusTypeDef status = transfer_frame_ex(ch, command, seq, payload, length, NULL, &ack);
  if (status != HAL_OK)
  {
    return status;
  }
  if (ack != SPI_ACK_OK)
  {
    g_fpga_spi_hw_channel_expected[ch->index] = SPI_ACK_OK;
    return HAL_ERROR;
  }
  return HAL_OK;
}

static fpga_spi_loopback_result_t expect_error_frame(fpga_spi_channel_t *ch,
                                                     uint32_t item,
                                                     uint8_t command,
                                                     const uint8_t *payload,
                                                     uint16_t length,
                                                     const fpga_spi_frame_options_t *options)
{
  uint8_t ack = 0U;
  HAL_StatusTypeDef status = transfer_frame_ex(ch, command, next_seq(ch),
                                               payload, length, options, &ack);
  if ((status != HAL_OK) || (ack != SPI_ACK_ERR))
  {
    return fail_channel(ch, item, 0U, SPI_ACK_ERR, ack);
  }
  return FPGA_SPI_TEST_PASS;
}

static fpga_spi_loopback_result_t read_status(fpga_spi_channel_t *ch,
                                              uint8_t store_baseline)
{
  const uint8_t *payload;

  if (transfer_frame(ch, SPI_CMD_READ_STATUS, next_seq(ch), NULL, SPI_STATUS_LEN) != HAL_OK)
  {
    return fail_channel(ch, FPGA_SPI_ITEM_STATUS_SIGNATURE, 0U,
                        SPI_ACK_OK, g_fpga_spi_hw_channel_actual[ch->index]);
  }

  payload = &s_rx_frame[FPGA_SPI_FRAME_HDR_LEN];
  if ((payload[0] != 0xC3U) || (payload[1] != 0x3CU))
  {
    return fail_channel(ch, FPGA_SPI_ITEM_STATUS_SIGNATURE, 0U, 0x3CC3U,
                        (uint32_t)payload[0] | ((uint32_t)payload[1] << 8));
  }

  g_fpga_spi_hw_frame_count[ch->index] = load_le32(&payload[2]);
  g_fpga_spi_hw_byte_count[ch->index] = load_le32(&payload[6]);
  g_fpga_spi_hw_crc_errors[ch->index] = load_le32(&payload[10]);
  g_fpga_spi_hw_header_errors[ch->index] = load_le32(&payload[14]);
  g_fpga_spi_hw_length_errors[ch->index] = load_le32(&payload[18]);
  g_fpga_spi_hw_last_error[ch->index] = payload[22];

  if (store_baseline != 0U)
  {
    ch->baseline_crc = g_fpga_spi_hw_crc_errors[ch->index];
    ch->baseline_header = g_fpga_spi_hw_header_errors[ch->index];
    ch->baseline_length = g_fpga_spi_hw_length_errors[ch->index];
  }

  record_item_pass(ch, FPGA_SPI_ITEM_STATUS_SIGNATURE);
  return FPGA_SPI_TEST_PASS;
}

static fpga_spi_loopback_result_t verify_error_counters(const fpga_spi_channel_t *ch,
                                                        uint32_t item,
                                                        uint32_t expected_crc,
                                                        uint32_t expected_header,
                                                        uint32_t expected_length,
                                                        uint8_t check_cmd_error)
{
  if (g_fpga_spi_hw_crc_errors[ch->index] != expected_crc)
  {
    return fail_channel(ch, item, 10U, expected_crc, g_fpga_spi_hw_crc_errors[ch->index]);
  }
  if (g_fpga_spi_hw_header_errors[ch->index] != expected_header)
  {
    return fail_channel(ch, item, 14U, expected_header, g_fpga_spi_hw_header_errors[ch->index]);
  }
  if (g_fpga_spi_hw_length_errors[ch->index] != expected_length)
  {
    return fail_channel(ch, item, 18U, expected_length, g_fpga_spi_hw_length_errors[ch->index]);
  }
  if ((check_cmd_error != 0U) && (g_fpga_spi_hw_last_error[ch->index] != SPI_ERR_CMD))
  {
    return fail_channel(ch, item, 22U, SPI_ERR_CMD, g_fpga_spi_hw_last_error[ch->index]);
  }
  return FPGA_SPI_TEST_PASS;
}

static HAL_StatusTypeDef issue_axil_write(fpga_spi_channel_t *ch,
                                           uint32_t address,
                                           uint32_t data,
                                           uint8_t strobe)
{
  uint8_t payload[12];
  store_le32(&payload[0], address);
  store_le32(&payload[4], data);
  store_le32(&payload[8], strobe & 0x0FU);
  ch->pending_cmd = SPI_CMD_AXIL_WRITE;
  ch->pending_seq = next_seq(ch);
  ch->pending_address = address;
  ch->response_retries = 0U;
  return transfer_frame(ch, ch->pending_cmd, ch->pending_seq, payload, sizeof(payload));
}

static HAL_StatusTypeDef issue_axil_read(fpga_spi_channel_t *ch, uint32_t address)
{
  uint8_t payload[4];
  store_le32(payload, address);
  ch->pending_cmd = SPI_CMD_AXIL_READ;
  ch->pending_seq = next_seq(ch);
  ch->pending_address = address;
  ch->response_retries = 0U;
  return transfer_frame(ch, ch->pending_cmd, ch->pending_seq, payload, sizeof(payload));
}

static int poll_axil_response(fpga_spi_channel_t *ch,
                              uint32_t *data,
                              uint8_t expected_status)
{
  const uint8_t *response;

  if (transfer_frame(ch, SPI_CMD_READ_MAILBOX, next_seq(ch), NULL, SPI_AXIL_RSP_LEN) != HAL_OK)
  {
    return -1;
  }

  response = &s_rx_frame[FPGA_SPI_FRAME_HDR_LEN];
  if ((response[3] != SPI_RSP_MARKER) ||
      (response[2] != ch->pending_seq) ||
      (response[1] != ch->pending_cmd))
  {
    ch->response_retries++;
    g_fpga_spi_axil_response_retries[ch->index]++;
    return (ch->response_retries < RESPONSE_RETRY_LIMIT) ? 0 : -1;
  }

  if ((response[0] != expected_status) ||
      (load_le32(&response[4]) != ch->pending_address))
  {
    return -1;
  }

  *data = load_le32(&response[8]);
  return 1;
}

static fpga_spi_loopback_result_t wait_axil_response(fpga_spi_channel_t *ch,
                                                     uint32_t item,
                                                     uint32_t index,
                                                     uint8_t expected_status,
                                                     uint32_t expected_data,
                                                     uint8_t check_data,
                                                     uint32_t *data)
{
  int state;

  do
  {
    state = poll_axil_response(ch, data, expected_status);
  } while (state == 0);

  if (state < 0)
  {
    return fail_channel(ch, item, index, expected_status, *data);
  }
  if ((check_data != 0U) && (*data != expected_data))
  {
    return fail_channel(ch, item, index, expected_data, *data);
  }
  return FPGA_SPI_TEST_PASS;
}

static fpga_spi_loopback_result_t raw_partial_frame(fpga_spi_channel_t *ch)
{
  static uint8_t tx[32] GPDMA_BUFFER;
  static uint8_t rx[32] GPDMA_BUFFER;
  HAL_StatusTypeDef status;

  tx[0] = SPI_MAGIC0;
  tx[1] = SPI_MAGIC1;
  tx[2] = SPI_CMD_AXIL_WRITE;
  rx[0] = 0U;
  rx[1] = 0U;
  rx[2] = 0U;

  cs_low(ch);
  status = spi_transfer_dma(ch->hspi, tx, rx, 3U);
  cs_high(ch);
  g_fpga_spi_hw_channel_hal_status[ch->index] = (uint32_t)status;

  for (uint32_t i = 0U; i < FPGA_SPI_LAST_FRAME_BYTES; ++i)
  {
    g_fpga_spi_hw_last_tx[ch->index][i] = (i < 3U) ? tx[i] : 0U;
    g_fpga_spi_hw_last_rx[ch->index][i] = (i < 3U) ? rx[i] : 0U;
  }

  if (status != HAL_OK)
  {
    return fail_channel(ch, FPGA_SPI_ITEM_PARTIAL_FRAME, 0U, HAL_OK, status);
  }
  return FPGA_SPI_TEST_PASS;
}

static fpga_spi_loopback_result_t run_protocol_error_tests(fpga_spi_channel_t *ch)
{
  uint8_t payload[FPGA_SPI_BAD_LENGTH_PAYLOAD];
  fpga_spi_frame_options_t options;
  uint32_t expected_crc = ch->baseline_crc;
  uint32_t expected_header = ch->baseline_header;
  uint32_t expected_length = ch->baseline_length;

  for (uint32_t i = 0U; i < sizeof(payload); ++i)
  {
    payload[i] = (uint8_t)i;
  }

  set_phase(ch, TEST_PHASE_BAD_CRC);
  store_le32(payload, CORE_SCRATCH_ADDR);
  options.bad_magic = 0U;
  options.bad_crc = 1U;
  options.wire_length = 4U;
  if (expect_error_frame(ch, FPGA_SPI_ITEM_BAD_CRC, SPI_CMD_AXIL_READ, payload, 4U, &options) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  expected_crc++;
  g_fpga_spi_hw_expected_crc_errors[ch->index]++;
  if (read_status(ch, 0U) != FPGA_SPI_TEST_PASS) return FPGA_SPI_TEST_FAIL;
  if (verify_error_counters(ch, FPGA_SPI_ITEM_BAD_CRC, expected_crc, expected_header, expected_length, 0U) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  record_item_pass(ch, FPGA_SPI_ITEM_BAD_CRC);

  set_phase(ch, TEST_PHASE_BAD_MAGIC);
  options.bad_magic = 1U;
  options.bad_crc = 0U;
  options.wire_length = 4U;
  if (expect_error_frame(ch, FPGA_SPI_ITEM_BAD_MAGIC, SPI_CMD_AXIL_READ, payload, 4U, &options) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  expected_header++;
  g_fpga_spi_hw_expected_header_errors[ch->index]++;
  if (read_status(ch, 0U) != FPGA_SPI_TEST_PASS) return FPGA_SPI_TEST_FAIL;
  if (verify_error_counters(ch, FPGA_SPI_ITEM_BAD_MAGIC, expected_crc, expected_header, expected_length, 0U) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  record_item_pass(ch, FPGA_SPI_ITEM_BAD_MAGIC);

  set_phase(ch, TEST_PHASE_BAD_LENGTH);
  options.bad_magic = 0U;
  options.bad_crc = 0U;
  options.wire_length = FPGA_SPI_BAD_LENGTH_PAYLOAD;
  if (expect_error_frame(ch, FPGA_SPI_ITEM_BAD_LENGTH, SPI_CMD_AXIL_READ, payload,
                         FPGA_SPI_BAD_LENGTH_PAYLOAD, &options) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  expected_length++;
  g_fpga_spi_hw_expected_length_errors[ch->index]++;
  if (read_status(ch, 0U) != FPGA_SPI_TEST_PASS) return FPGA_SPI_TEST_FAIL;
  if (verify_error_counters(ch, FPGA_SPI_ITEM_BAD_LENGTH, expected_crc, expected_header, expected_length, 0U) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  record_item_pass(ch, FPGA_SPI_ITEM_BAD_LENGTH);

  set_phase(ch, TEST_PHASE_BAD_COMMAND);
  options.bad_magic = 0U;
  options.bad_crc = 0U;
  options.wire_length = 0U;
  if (expect_error_frame(ch, FPGA_SPI_ITEM_BAD_COMMAND, SPI_CMD_UNSUPPORTED, NULL, 0U, &options) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  g_fpga_spi_hw_expected_cmd_errors[ch->index]++;
  if (read_status(ch, 0U) != FPGA_SPI_TEST_PASS) return FPGA_SPI_TEST_FAIL;
  if (verify_error_counters(ch, FPGA_SPI_ITEM_BAD_COMMAND, expected_crc, expected_header, expected_length, 1U) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  record_item_pass(ch, FPGA_SPI_ITEM_BAD_COMMAND);

  set_phase(ch, TEST_PHASE_PARTIAL_FRAME);
  if (raw_partial_frame(ch) != FPGA_SPI_TEST_PASS) return FPGA_SPI_TEST_FAIL;
  if (read_status(ch, 0U) != FPGA_SPI_TEST_PASS) return FPGA_SPI_TEST_FAIL;
  if (verify_error_counters(ch, FPGA_SPI_ITEM_PARTIAL_FRAME, expected_crc, expected_header, expected_length, 0U) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  record_item_pass(ch, FPGA_SPI_ITEM_PARTIAL_FRAME);

  ch->baseline_crc = expected_crc;
  ch->baseline_header = expected_header;
  ch->baseline_length = expected_length;
  return FPGA_SPI_TEST_PASS;
}

static fpga_spi_loopback_result_t run_axi_control_tests(fpga_spi_channel_t *ch)
{
  uint32_t data = 0U;
  uint32_t scratch = 0xC001CAFEUL ^ ch->salt;

  set_phase(ch, TEST_PHASE_CORE_ID);
  if (issue_axil_read(ch, CORE_ID_ADDR) != HAL_OK)
    return fail_channel(ch, FPGA_SPI_ITEM_CORE_ID, CORE_ID_ADDR, HAL_OK, g_fpga_spi_hw_channel_hal_status[ch->index]);
  if (wait_axil_response(ch, FPGA_SPI_ITEM_CORE_ID, CORE_ID_ADDR, AXI_RESP_OKAY, CORE_ID_VALUE, 1U, &data) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  g_fpga_spi_axil_control_reads[ch->index]++;
  record_item_pass(ch, FPGA_SPI_ITEM_CORE_ID);

  set_phase(ch, TEST_PHASE_READONLY_DECERR);
  if (issue_axil_write(ch, CORE_ID_ADDR, 0xDEADBEEFUL, 0x0FU) != HAL_OK)
    return fail_channel(ch, FPGA_SPI_ITEM_READONLY_DECERR, CORE_ID_ADDR, HAL_OK, g_fpga_spi_hw_channel_hal_status[ch->index]);
  if (wait_axil_response(ch, FPGA_SPI_ITEM_READONLY_DECERR, CORE_ID_ADDR, AXI_RESP_DECERR, 0U, 0U, &data) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  record_item_pass(ch, FPGA_SPI_ITEM_READONLY_DECERR);

  set_phase(ch, TEST_PHASE_UNMAPPED_DECERR);
  if (issue_axil_read(ch, UNMAPPED_ADDR) != HAL_OK)
    return fail_channel(ch, FPGA_SPI_ITEM_UNMAPPED_DECERR, UNMAPPED_ADDR, HAL_OK, g_fpga_spi_hw_channel_hal_status[ch->index]);
  if (wait_axil_response(ch, FPGA_SPI_ITEM_UNMAPPED_DECERR, UNMAPPED_ADDR, AXI_RESP_DECERR, 0U, 0U, &data) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  record_item_pass(ch, FPGA_SPI_ITEM_UNMAPPED_DECERR);

  set_phase(ch, TEST_PHASE_SCRATCH);
  if (issue_axil_write(ch, CORE_SCRATCH_ADDR, scratch, 0x0FU) != HAL_OK)
    return fail_channel(ch, FPGA_SPI_ITEM_SCRATCH, CORE_SCRATCH_ADDR, HAL_OK, g_fpga_spi_hw_channel_hal_status[ch->index]);
  if (wait_axil_response(ch, FPGA_SPI_ITEM_SCRATCH, CORE_SCRATCH_ADDR, AXI_RESP_OKAY, 0U, 0U, &data) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  g_fpga_spi_axil_control_writes[ch->index]++;
  if (issue_axil_read(ch, CORE_SCRATCH_ADDR) != HAL_OK)
    return fail_channel(ch, FPGA_SPI_ITEM_SCRATCH, CORE_SCRATCH_ADDR, HAL_OK, g_fpga_spi_hw_channel_hal_status[ch->index]);
  if (wait_axil_response(ch, FPGA_SPI_ITEM_SCRATCH, CORE_SCRATCH_ADDR, AXI_RESP_OKAY, scratch, 1U, &data) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  g_fpga_spi_axil_control_reads[ch->index]++;
  record_item_pass(ch, FPGA_SPI_ITEM_SCRATCH);

  set_phase(ch, TEST_PHASE_WSTRB);
  for (uint32_t lane = 0U; lane < 4U; ++lane)
  {
    uint32_t shift = lane * 8U;
    uint32_t byte_value = (uint32_t)(0xA0U + lane + (ch->index * 0x10U));
    uint32_t lane_mask = 0xFFUL << shift;
    scratch = (scratch & ~lane_mask) | (byte_value << shift);
    if (issue_axil_write(ch, CORE_SCRATCH_ADDR, byte_value << shift, (uint8_t)(1U << lane)) != HAL_OK)
      return fail_channel(ch, FPGA_SPI_ITEM_WSTRB, lane, HAL_OK, g_fpga_spi_hw_channel_hal_status[ch->index]);
    if (wait_axil_response(ch, FPGA_SPI_ITEM_WSTRB, lane, AXI_RESP_OKAY, 0U, 0U, &data) != FPGA_SPI_TEST_PASS)
      return FPGA_SPI_TEST_FAIL;
  }
  if (issue_axil_read(ch, CORE_SCRATCH_ADDR) != HAL_OK)
    return fail_channel(ch, FPGA_SPI_ITEM_WSTRB, CORE_SCRATCH_ADDR, HAL_OK, g_fpga_spi_hw_channel_hal_status[ch->index]);
  if (wait_axil_response(ch, FPGA_SPI_ITEM_WSTRB, CORE_SCRATCH_ADDR, AXI_RESP_OKAY, scratch, 1U, &data) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  record_item_pass(ch, FPGA_SPI_ITEM_WSTRB);

  return FPGA_SPI_TEST_PASS;
}

static fpga_spi_loopback_result_t run_bram_tests(fpga_spi_channel_t *ch)
{
  uint32_t data = 0U;
  uint32_t boundary_value = 0x13579BDFUL ^ ch->salt;

  set_phase(ch, TEST_PHASE_BOUNDARY);
  if (issue_axil_write(ch, DATA_LAST_ADDR, boundary_value, 0x0FU) != HAL_OK)
    return fail_channel(ch, FPGA_SPI_ITEM_BRAM_BOUNDARY, DATA_LAST_ADDR, HAL_OK, g_fpga_spi_hw_channel_hal_status[ch->index]);
  if (wait_axil_response(ch, FPGA_SPI_ITEM_BRAM_BOUNDARY, DATA_LAST_ADDR, AXI_RESP_OKAY, 0U, 0U, &data) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  if (issue_axil_read(ch, DATA_LAST_ADDR) != HAL_OK)
    return fail_channel(ch, FPGA_SPI_ITEM_BRAM_BOUNDARY, DATA_LAST_ADDR, HAL_OK, g_fpga_spi_hw_channel_hal_status[ch->index]);
  if (wait_axil_response(ch, FPGA_SPI_ITEM_BRAM_BOUNDARY, DATA_LAST_ADDR, AXI_RESP_OKAY, boundary_value, 1U, &data) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  record_item_pass(ch, FPGA_SPI_ITEM_BRAM_BOUNDARY);

  set_phase(ch, TEST_PHASE_BRAM_WRITE);
  for (uint32_t i = 0U; i < DATA_TEST_WORDS; ++i)
  {
    uint32_t value = data_pattern(i, ch->salt);
    if (issue_axil_write(ch, DATA_BASE_ADDR + (i * 4U), value, 0x0FU) != HAL_OK)
      return fail_channel(ch, FPGA_SPI_ITEM_BRAM_BULK, i, HAL_OK, g_fpga_spi_hw_channel_hal_status[ch->index]);
    if (wait_axil_response(ch, FPGA_SPI_ITEM_BRAM_BULK, i, AXI_RESP_OKAY, 0U, 0U, &data) != FPGA_SPI_TEST_PASS)
      return FPGA_SPI_TEST_FAIL;
    g_fpga_spi_axil_words_written[ch->index] = i + 1U;
  }

  set_phase(ch, TEST_PHASE_BRAM_READ);
  for (uint32_t i = 0U; i < DATA_TEST_WORDS; ++i)
  {
    uint32_t expected = data_pattern(i, ch->salt);
    if (issue_axil_read(ch, DATA_BASE_ADDR + (i * 4U)) != HAL_OK)
      return fail_channel(ch, FPGA_SPI_ITEM_BRAM_BULK, i, HAL_OK, g_fpga_spi_hw_channel_hal_status[ch->index]);
    if (wait_axil_response(ch, FPGA_SPI_ITEM_BRAM_BULK, i, AXI_RESP_OKAY, expected, 1U, &data) != FPGA_SPI_TEST_PASS)
      return FPGA_SPI_TEST_FAIL;
    g_fpga_spi_axil_words_read[ch->index] = i + 1U;
    g_fpga_spi_axil_bytes_verified[ch->index] = (i + 1U) * 4U;
  }
  record_item_pass(ch, FPGA_SPI_ITEM_BRAM_BULK);

  return FPGA_SPI_TEST_PASS;
}

static fpga_spi_loopback_result_t run_channel_test(fpga_spi_channel_t *ch)
{
  ch->seq = 0U;
  ch->sequence_wrapped = 0U;
  ch->response_retries = 0U;
  cs_high(ch);
  clear_channel_state(ch);

  set_phase(ch, TEST_PHASE_STATUS_BASELINE);
  if (read_status(ch, 1U) != FPGA_SPI_TEST_PASS) return FPGA_SPI_TEST_FAIL;
  if (run_protocol_error_tests(ch) != FPGA_SPI_TEST_PASS) return FPGA_SPI_TEST_FAIL;
  if (run_axi_control_tests(ch) != FPGA_SPI_TEST_PASS) return FPGA_SPI_TEST_FAIL;
  if (run_bram_tests(ch) != FPGA_SPI_TEST_PASS) return FPGA_SPI_TEST_FAIL;

  if (ch->sequence_wrapped != 0U)
  {
    record_item_pass(ch, FPGA_SPI_ITEM_SEQUENCE_WRAP);
  }
  else
  {
    return fail_channel(ch, FPGA_SPI_ITEM_SEQUENCE_WRAP, 0U, 1U, 0U);
  }

  set_phase(ch, TEST_PHASE_FINAL_STATUS);
  if (read_status(ch, 0U) != FPGA_SPI_TEST_PASS) return FPGA_SPI_TEST_FAIL;
  if (verify_error_counters(ch, FPGA_SPI_ITEM_FINAL_STATUS,
                            ch->baseline_crc, ch->baseline_header,
                            ch->baseline_length, 0U) != FPGA_SPI_TEST_PASS)
    return FPGA_SPI_TEST_FAIL;
  if (g_fpga_spi_axil_response_retries[ch->index] > RESPONSE_RETRY_LIMIT)
    return fail_channel(ch, FPGA_SPI_ITEM_FINAL_STATUS, RESPONSE_RETRY_LIMIT,
                        RESPONSE_RETRY_LIMIT, g_fpga_spi_axil_response_retries[ch->index]);
  if (g_fpga_spi_hw_channel_first_mismatch_index[ch->index] != 0xFFFFFFFFUL)
    return FPGA_SPI_TEST_FAIL;
  record_item_pass(ch, FPGA_SPI_ITEM_FINAL_STATUS);

  set_phase(ch, TEST_PHASE_PASS);
  return ((g_fpga_spi_hw_channel_item_pass_mask[ch->index] & FPGA_SPI_ITEM_ALL_MASK) == FPGA_SPI_ITEM_ALL_MASK) ?
         FPGA_SPI_TEST_PASS : fail_channel(ch, FPGA_SPI_ITEM_ALL_MASK, 0U,
                                           FPGA_SPI_ITEM_ALL_MASK,
                                           g_fpga_spi_hw_channel_item_pass_mask[ch->index]);
}

static void configure_test_speed(void)
{
  RCC_PeriphCLKInitTypeDef clock = {0};
  SPI_HandleTypeDef *handles[FPGA_SPI_CHANNEL_COUNT] = {
    &hspi2, &hspi3, &hspi4, &hspi5
  };

  clock.PeriphClockSelection = RCC_PERIPHCLK_SPI2 | RCC_PERIPHCLK_SPI3 |
                               RCC_PERIPHCLK_SPI4 | RCC_PERIPHCLK_SPI5;
  clock.Spi2ClockSelection = RCC_SPI2CLKSOURCE_IC8;
  clock.Spi3ClockSelection = RCC_SPI3CLKSOURCE_IC8;
  clock.Spi4ClockSelection = RCC_SPI4CLKSOURCE_IC9;
  clock.Spi5ClockSelection = RCC_SPI5CLKSOURCE_IC9;
  clock.ICSelection[RCC_IC8].ClockSelection = RCC_ICCLKSOURCE_PLL2;
  clock.ICSelection[RCC_IC8].ClockDivider = 8U;
  clock.ICSelection[RCC_IC9].ClockSelection = RCC_ICCLKSOURCE_PLL2;
  clock.ICSelection[RCC_IC9].ClockDivider = 16U;
  if (HAL_RCCEx_PeriphCLKConfig(&clock) != HAL_OK)
  {
    for (uint32_t i = 0U; i < FPGA_SPI_CHANNEL_COUNT; ++i)
    {
      g_fpga_spi_hw_channel_hal_status[i] = HAL_ERROR;
    }
  }

  for (uint32_t i = 0U; i < FPGA_SPI_CHANNEL_COUNT; ++i)
  {
    handles[i]->Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_32;
    handles[i]->Init.CLKPhase = SPI_PHASE_1EDGE;
    handles[i]->Init.CLKPolarity = SPI_POLARITY_LOW;
    if (HAL_SPI_Init(handles[i]) != HAL_OK)
    {
      g_fpga_spi_hw_channel_hal_status[i] = HAL_ERROR;
    }
  }
  g_fpga_spi_hw_baud_prescaler = 0x00200020UL;
}

void fpga_spi_loopback_init(void)
{
  g_fpga_spi_hw_sample_count = 0U;
  g_fpga_spi_hw_result = FPGA_SPI_TEST_IDLE;
  g_fpga_spi_hw_pass_mask = 0U;
  g_fpga_spi_hw_fail_mask = 0U;
  g_fpga_spi_hw_required_item_mask = FPGA_SPI_ITEM_ALL_MASK;
  g_fpga_spi_hw_words_total = DATA_TEST_WORDS;

  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_1, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOD, GPIO_PIN_7, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_11, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOH, GPIO_PIN_6, GPIO_PIN_SET);
  configure_test_speed();

  (void)fpga_spi_loopback_selftest();
}

static fpga_spi_loopback_result_t run_spi_diag_test(void)
{
  static const uint8_t signatures[FPGA_SPI_CHANNEL_COUNT] = {
    0xD2U, 0xD3U, 0xD4U, 0xD5U
  };
  static const uint8_t xor_masks[FPGA_SPI_CHANNEL_COUNT] = {
    0x22U, 0x33U, 0x44U, 0x55U
  };
  uint32_t pass_mask = 0U;
  uint32_t fail_mask = 0U;
  fpga_spi_channel_t channels[FPGA_SPI_CHANNEL_COUNT] = {
    {FPGA_SPI_CH_SPI2, &hspi2, GPIOC, GPIO_PIN_1, FPGA_SPI2_MASK, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U},
    {FPGA_SPI_CH_SPI3, &hspi3, GPIOD, GPIO_PIN_7, FPGA_SPI3_MASK, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U},
    {FPGA_SPI_CH_SPI4, &hspi4, GPIOE, GPIO_PIN_11, FPGA_SPI4_MASK, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U},
    {FPGA_SPI_CH_SPI5, &hspi5, GPIOH, GPIO_PIN_6, FPGA_SPI5_MASK, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U}
  };

  for (uint32_t i = 0U; i < FPGA_SPI_CHANNEL_COUNT; ++i)
  {
    static uint8_t tx[FPGA_SPI_CHANNEL_COUNT][32] GPDMA_BUFFER;
    static uint8_t rx[FPGA_SPI_CHANNEL_COUNT][32] GPDMA_BUFFER;
    uint8_t expected[FPGA_SPI_DIAG_BYTES] = {
      signatures[i],
      (uint8_t)((0x10U + i) ^ xor_masks[i]),
      (uint8_t)((0x20U + i) ^ xor_masks[i]),
      (uint8_t)((0x30U + i) ^ xor_masks[i])
    };
    HAL_StatusTypeDef status;
    uint32_t mismatch = 0xFFFFFFFFUL;

    tx[i][0] = (uint8_t)(0x10U + i);
    tx[i][1] = (uint8_t)(0x20U + i);
    tx[i][2] = (uint8_t)(0x30U + i);
    tx[i][3] = (uint8_t)(0x40U + i);
    for (uint32_t byte = 0U; byte < FPGA_SPI_DIAG_BYTES; ++byte)
    {
      rx[i][byte] = 0U;
    }

    cs_low(&channels[i]);
    status = spi_transfer_dma(channels[i].hspi, tx[i], rx[i],
                              FPGA_SPI_DIAG_BYTES);
    cs_high(&channels[i]);

    g_fpga_spi_hw_channel_hal_status[i] = (uint32_t)status;
    g_fpga_spi_hw_channel_item_pass_mask[i] = 0U;
    g_fpga_spi_hw_channel_item_fail_mask[i] = 0U;
    g_fpga_spi_hw_channel_first_mismatch_index[i] = 0xFFFFFFFFUL;
    for (uint32_t byte = 0U; byte < FPGA_SPI_LAST_FRAME_BYTES; ++byte)
    {
      g_fpga_spi_hw_last_tx[i][byte] = (byte < FPGA_SPI_DIAG_BYTES) ? tx[i][byte] : 0U;
      g_fpga_spi_hw_last_rx[i][byte] = (byte < FPGA_SPI_DIAG_BYTES) ? rx[i][byte] : 0U;
    }
    for (uint32_t byte = 0U; byte < FPGA_SPI_DIAG_BYTES; ++byte)
    {
      g_fpga_spi_diag_expected[i][byte] = expected[byte];
      if ((mismatch == 0xFFFFFFFFUL) && (rx[i][byte] != expected[byte]))
      {
        mismatch = byte;
      }
    }

    if ((status == HAL_OK) && (mismatch == 0xFFFFFFFFUL))
    {
      pass_mask |= channels[i].mask;
      g_fpga_spi_hw_channel_item_pass_mask[i] = 1U;
      g_fpga_spi_hw_channel_phase[i] = TEST_PHASE_PASS;
    }
    else
    {
      fail_mask |= channels[i].mask;
      g_fpga_spi_hw_channel_item_fail_mask[i] = 1U;
      g_fpga_spi_hw_channel_first_mismatch_index[i] = mismatch;
      if (mismatch < FPGA_SPI_DIAG_BYTES)
      {
        g_fpga_spi_hw_channel_expected[i] = expected[mismatch];
        g_fpga_spi_hw_channel_actual[i] = rx[i][mismatch];
      }
      g_fpga_spi_hw_channel_phase[i] = TEST_PHASE_FAIL;
    }
  }

  g_fpga_spi_hw_pass_mask = pass_mask;
  g_fpga_spi_hw_fail_mask = fail_mask;
  g_fpga_spi_hw_sample_count++;
  g_fpga_spi_hw_result = ((pass_mask == FPGA_SPI_ALL_CHANNEL_MASK) && (fail_mask == 0U)) ?
                          FPGA_SPI_TEST_PASS : FPGA_SPI_TEST_FAIL;
  return (fpga_spi_loopback_result_t)g_fpga_spi_hw_result;
}

fpga_spi_loopback_result_t fpga_spi_loopback_selftest(void)
{
#if FPGA_SPI_DIAG_MODE
  return run_spi_diag_test();
#else
  uint32_t pass_mask = 0U;
  uint32_t fail_mask = 0U;
  fpga_spi_channel_t channels[FPGA_SPI_CHANNEL_COUNT] = {
    {FPGA_SPI_CH_SPI2, &hspi2, GPIOC, GPIO_PIN_1, FPGA_SPI2_MASK, 0x22220000UL, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U},
    {FPGA_SPI_CH_SPI3, &hspi3, GPIOD, GPIO_PIN_7, FPGA_SPI3_MASK, 0x33330000UL, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U},
    {FPGA_SPI_CH_SPI4, &hspi4, GPIOE, GPIO_PIN_11, FPGA_SPI4_MASK, 0x44440000UL, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U},
    {FPGA_SPI_CH_SPI5, &hspi5, GPIOH, GPIO_PIN_6, FPGA_SPI5_MASK, 0x55550000UL, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U}
  };

  for (uint32_t i = 0U; i < FPGA_SPI_CHANNEL_COUNT; ++i)
  {
    if (run_channel_test(&channels[i]) == FPGA_SPI_TEST_PASS)
    {
      pass_mask |= channels[i].mask;
    }
    else
    {
      fail_mask |= channels[i].mask;
    }
  }

  g_fpga_spi_hw_pass_mask = pass_mask;
  g_fpga_spi_hw_fail_mask = fail_mask;
  g_fpga_spi_hw_sample_count++;
  g_fpga_spi_hw_result = ((pass_mask == FPGA_SPI_ALL_CHANNEL_MASK) && (fail_mask == 0U)) ?
                          FPGA_SPI_TEST_PASS : FPGA_SPI_TEST_FAIL;

  return (fpga_spi_loopback_result_t)g_fpga_spi_hw_result;
#endif
}

void fpga_spi_gpdma_startup_test(void)
{
  g_fpga_spi_gpdma_test_done = 0U;
  g_fpga_spi_gpdma_test_result = (uint32_t)fpga_spi_loopback_selftest();
  g_fpga_spi_gpdma_test_pass_mask = g_fpga_spi_hw_pass_mask;
  g_fpga_spi_gpdma_test_fail_mask = g_fpga_spi_hw_fail_mask;
  __DSB();
  g_fpga_spi_gpdma_test_done = 0x47504431UL; /* "GPD1" */
  __DSB();
}
