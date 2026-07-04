/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    fpga_spi_loopback.c
  * @brief   AD9288 channel-A/B capture validation over FPGA SPI2/SPI3 AXI-Lite.
  ******************************************************************************
  */
/* USER CODE END Header */

#include "fpga_spi_loopback.h"

#include "gpdma.h"
#include "spi.h"
#include "tx_api.h"
#include <stddef.h>

#define SPI_MAGIC0              0xA5U
#define SPI_MAGIC1              0x5AU
#define SPI_CMD_READ_MAILBOX    0x20U
#define SPI_CMD_AXIL_WRITE      0x30U
#define SPI_CMD_AXIL_READ       0x31U
#define SPI_ACK_OK              0x5EU
#define SPI_TIMEOUT_MS          1000U
#define SPI_AXIL_RSP_LEN        12U
#define SPI_RSP_MARKER          0x53U
#define SPI_USE_GPDMA           1U

#define AD9288_BASE_ADDR        0x02000000UL
#define AD9288_ID_ADDR          (AD9288_BASE_ADDR + 0x0000UL)
#define AD9288_VERSION_ADDR     (AD9288_BASE_ADDR + 0x0004UL)
#define AD9288_CAPABILITY_ADDR  (AD9288_BASE_ADDR + 0x0008UL)
#define AD9288_SCRATCH_ADDR     (AD9288_BASE_ADDR + 0x000CUL)
#define AD9288_CONTROL_ADDR     (AD9288_BASE_ADDR + 0x0010UL)
#define AD9288_FRONTEND_ADDR    (AD9288_BASE_ADDR + 0x0014UL)
#define AD9288_STATUS_ADDR      (AD9288_BASE_ADDR + 0x0018UL)
#define AD9288_SAMPLE_COUNT_ADDR (AD9288_BASE_ADDR + 0x001CUL)
#define AD9288_DROP_COUNT_ADDR  (AD9288_BASE_ADDR + 0x0020UL)
#define AD9288_OVERFLOW_COUNT_ADDR (AD9288_BASE_ADDR + 0x0024UL)
#define AD9288_ADC_A_LAST_ADDR  (AD9288_BASE_ADDR + 0x0028UL)
#define AD9288_ADC_B_LAST_ADDR  (AD9288_BASE_ADDR + 0x002CUL)
#define AD9288_ADC_A_MINMAX_ADDR (AD9288_BASE_ADDR + 0x0030UL)
#define AD9288_ADC_B_MINMAX_ADDR (AD9288_BASE_ADDR + 0x0034UL)
#define AD9288_CAPTURE_CONTROL_ADDR (AD9288_BASE_ADDR + 0x0040UL)
#define AD9288_CAPTURE_STATUS_ADDR (AD9288_BASE_ADDR + 0x0044UL)
#define AD9288_CAPTURE_LENGTH_ADDR (AD9288_BASE_ADDR + 0x0048UL)
#define AD9288_CAPTURE_COUNT_ADDR (AD9288_BASE_ADDR + 0x004CUL)
#define AD9288_CAPTURE_SEQUENCE_ADDR (AD9288_BASE_ADDR + 0x0050UL)
#define AD9288_CAPTURE_FORMAT_ADDR (AD9288_BASE_ADDR + 0x0054UL)
#define AD9288_IRQ_PENDING_ADDR (AD9288_BASE_ADDR + 0x0060UL)
#define AD9288_IRQ_ENABLE_ADDR  (AD9288_BASE_ADDR + 0x0064UL)
#define AD9288_IRQ_VECTOR_ADDR  (AD9288_BASE_ADDR + 0x0068UL)
#define AD9288_ERROR_CODE_ADDR  (AD9288_BASE_ADDR + 0x006CUL)
#define AD9288_ERROR_INFO_ADDR  (AD9288_BASE_ADDR + 0x0070UL)
#define AD9288_DATA_ADDR        (AD9288_BASE_ADDR + 0x1000UL)
#define AD9288_ID_VALUE         0x41393238UL
#define AD9288_VERSION_VALUE    0x00010000UL
#define AD9288_CAPABILITY_MASK  0x0000007FUL
#define AD9288_CAPTURE_FORMAT_VALUE 0x01020008UL
#define AD9288_SAMPLE_COUNT     4096UL
#define AD9288_WORD_COUNT       (AD9288_SAMPLE_COUNT / 4UL)
#define AD9288_RANGE_MIN        24
#define AD9288_ZERO_CROSS_MIN   2UL
#define AD9288_SAT_MAX          (AD9288_SAMPLE_COUNT / 5UL)
#define AD9288_RESPONSE_RETRIES 100U
#define AD9288_CONTROL_ENABLE   (1UL << 0)
#define AD9288_CONTROL_CLEAR_OVF (1UL << 2)
#define AD9288_CONTROL_CLEAR_STATS (1UL << 3)
#define AD9288_CONTROL_FREEZE_STATS (1UL << 4)
#define AD9288_CAPTURE_START    (1UL << 0)
#define AD9288_CAPTURE_CLEAR_DONE (1UL << 2)
#define AD9288_CAPTURE_DONE_BIT (1UL << 2)
#define AD9288_IRQ_CAPTURE_DONE (1UL << 0)
#define AD9288_IRQ_TEST_MASK    0x00000007UL

typedef struct
{
  SPI_HandleTypeDef *hspi;
  GPIO_TypeDef *cs_port;
  uint16_t cs_pin;
  uint8_t seq;
  uint8_t pending_seq;
  uint8_t pending_cmd;
  uint32_t pending_address;
  uint32_t response_retries;
  volatile uint32_t *last_hal_status;
} fpga_spi_channel_t;

typedef struct
{
  fpga_spi_channel_t spi;
  uint32_t id_value;
  uint32_t pass_mask;
  volatile uint8_t *samples;
  volatile uint32_t *capture_count;
  volatile uint32_t *capture_seq;
  volatile int32_t *min_value;
  volatile int32_t *max_value;
  volatile int32_t *mean_value;
  volatile uint32_t *range_value;
  volatile uint32_t *zero_crossings;
  volatile uint32_t *pass_count;
  volatile uint32_t *fail_count;
  volatile uint32_t *last_result;
  volatile uint32_t *last_error;
  volatile uint32_t *last_status;
  volatile uint32_t *last_capture_status;
  volatile uint32_t *last_id;
  volatile uint32_t *last_version;
  volatile uint32_t *last_capability;
  volatile uint32_t *last_frontend;
  volatile uint32_t *last_sample_count;
  volatile uint32_t *last_drop_count;
  volatile uint32_t *last_overflow_count;
  volatile uint32_t *last_hw_last;
  volatile uint32_t *last_hw_minmax;
  volatile uint32_t *last_capture_format;
  volatile uint32_t *last_irq_pending;
  volatile uint32_t *last_irq_vector;
  volatile uint32_t *last_error_code;
  volatile uint32_t *last_error_info;
  volatile uint32_t *last_word_index;
  volatile uint32_t *flat_run_max;
  volatile uint32_t *saturation_count;
  uint32_t last_sample_addr;
  uint32_t minmax_addr;
  uint8_t frontend_owner;
} ad9288_capture_channel_t;

enum
{
  AD9288_RESULT_IDLE = 0,
  AD9288_RESULT_PASS = 1,
  AD9288_RESULT_FAIL = 2
};

enum
{
  AD9288_ERR_NONE = 0,
  AD9288_ERR_SPI = 1,
  AD9288_ERR_ID = 2,
  AD9288_ERR_START = 3,
  AD9288_ERR_TIMEOUT = 4,
  AD9288_ERR_COUNT = 5,
  AD9288_ERR_READBACK = 6,
  AD9288_ERR_RANGE = 7,
  AD9288_ERR_FLAT = 8,
  AD9288_ERR_ZERO_CROSS = 9,
  AD9288_ERR_SATURATION = 10,
  AD9288_ERR_VERSION = 11,
  AD9288_ERR_CAPABILITY = 12,
  AD9288_ERR_SCRATCH = 13,
  AD9288_ERR_FRONTEND = 14,
  AD9288_ERR_STATS = 15,
  AD9288_ERR_CAPTURE_STATUS = 16,
  AD9288_ERR_CAPTURE_FORMAT = 17,
  AD9288_ERR_IRQ = 18
};

static uint8_t s_tx_frame[FPGA_SPI_MAX_FRAME_LEN] GPDMA_BUFFER;
static uint8_t s_rx_frame[FPGA_SPI_MAX_FRAME_LEN] GPDMA_BUFFER;

volatile uint8_t g_ad9288_capture_samples[AD9288_SAMPLE_COUNT] GPDMA_BUFFER;
volatile uint32_t g_ad9288_capture_count;
volatile uint32_t g_ad9288_capture_seq;
volatile int32_t g_ad9288_min;
volatile int32_t g_ad9288_max;
volatile int32_t g_ad9288_mean;
volatile uint32_t g_ad9288_range;
volatile uint32_t g_ad9288_zero_crossings;
volatile uint32_t g_ad9288_pass_count;
volatile uint32_t g_ad9288_fail_count;
volatile uint32_t g_ad9288_last_result;
volatile uint32_t g_ad9288_last_error;
volatile uint32_t g_ad9288_last_status;
volatile uint32_t g_ad9288_last_capture_status;
volatile uint32_t g_ad9288_last_id;
volatile uint32_t g_ad9288_last_version;
volatile uint32_t g_ad9288_last_capability;
volatile uint32_t g_ad9288_last_frontend;
volatile uint32_t g_ad9288_last_sample_count;
volatile uint32_t g_ad9288_last_drop_count;
volatile uint32_t g_ad9288_last_overflow_count;
volatile uint32_t g_ad9288_last_hw_last;
volatile uint32_t g_ad9288_last_hw_minmax;
volatile uint32_t g_ad9288_last_capture_format;
volatile uint32_t g_ad9288_last_irq_pending;
volatile uint32_t g_ad9288_last_irq_vector;
volatile uint32_t g_ad9288_last_error_code;
volatile uint32_t g_ad9288_last_error_info;
volatile uint32_t g_ad9288_last_hal_status;
volatile uint32_t g_ad9288_last_word_index;
volatile uint32_t g_ad9288_flat_run_max;
volatile uint32_t g_ad9288_saturation_count;

volatile uint8_t g_ad9288_b_capture_samples[AD9288_SAMPLE_COUNT] GPDMA_BUFFER;
volatile uint32_t g_ad9288_b_capture_count;
volatile uint32_t g_ad9288_b_capture_seq;
volatile int32_t g_ad9288_b_min;
volatile int32_t g_ad9288_b_max;
volatile int32_t g_ad9288_b_mean;
volatile uint32_t g_ad9288_b_range;
volatile uint32_t g_ad9288_b_zero_crossings;
volatile uint32_t g_ad9288_b_pass_count;
volatile uint32_t g_ad9288_b_fail_count;
volatile uint32_t g_ad9288_b_last_result;
volatile uint32_t g_ad9288_b_last_error;
volatile uint32_t g_ad9288_b_last_status;
volatile uint32_t g_ad9288_b_last_capture_status;
volatile uint32_t g_ad9288_b_last_id;
volatile uint32_t g_ad9288_b_last_version;
volatile uint32_t g_ad9288_b_last_capability;
volatile uint32_t g_ad9288_b_last_frontend;
volatile uint32_t g_ad9288_b_last_sample_count;
volatile uint32_t g_ad9288_b_last_drop_count;
volatile uint32_t g_ad9288_b_last_overflow_count;
volatile uint32_t g_ad9288_b_last_hw_last;
volatile uint32_t g_ad9288_b_last_hw_minmax;
volatile uint32_t g_ad9288_b_last_capture_format;
volatile uint32_t g_ad9288_b_last_irq_pending;
volatile uint32_t g_ad9288_b_last_irq_vector;
volatile uint32_t g_ad9288_b_last_error_code;
volatile uint32_t g_ad9288_b_last_error_info;
volatile uint32_t g_ad9288_b_last_hal_status;
volatile uint32_t g_ad9288_b_last_word_index;
volatile uint32_t g_ad9288_b_flat_run_max;
volatile uint32_t g_ad9288_b_saturation_count;

volatile uint32_t g_fpga_spi_hw_sample_count;
volatile uint32_t g_fpga_spi_hw_result;
volatile uint32_t g_fpga_spi_hw_pass_mask;
volatile uint32_t g_fpga_spi_hw_fail_mask;
volatile uint32_t g_fpga_spi_hw_required_item_mask = FPGA_SPI_ITEM_ALL_MASK;
volatile uint32_t g_fpga_spi_hw_baud_prescaler;
volatile uint32_t g_fpga_spi_hw_words_total = AD9288_WORD_COUNT;
volatile uint32_t g_fpga_spi_gpdma_test_done GPDMA_BUFFER;
volatile uint32_t g_fpga_spi_gpdma_test_result GPDMA_BUFFER;
volatile uint32_t g_fpga_spi_gpdma_test_pass_mask GPDMA_BUFFER;
volatile uint32_t g_fpga_spi_gpdma_test_fail_mask GPDMA_BUFFER;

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

static void cs_high(const fpga_spi_channel_t *ch)
{
  HAL_GPIO_WritePin(ch->cs_port, ch->cs_pin, GPIO_PIN_SET);
}

static void cs_low(const fpga_spi_channel_t *ch)
{
  HAL_GPIO_WritePin(ch->cs_port, ch->cs_pin, GPIO_PIN_RESET);
}

static uint8_t next_seq(fpga_spi_channel_t *ch)
{
  uint8_t seq = ch->seq;
  ch->seq = (uint8_t)(ch->seq + 1U);
  return seq;
}

static HAL_StatusTypeDef spi_transfer(SPI_HandleTypeDef *hspi,
                                      uint8_t *tx,
                                      uint8_t *rx,
                                      uint16_t length)
{
#if SPI_USE_GPDMA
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

static HAL_StatusTypeDef transfer_frame(fpga_spi_channel_t *ch,
                                        uint8_t command,
                                        uint8_t seq,
                                        const uint8_t *payload,
                                        uint16_t length)
{
  uint32_t crc = 0xFFFFFFFFUL;
  uint16_t frame_len;
  HAL_StatusTypeDef status;

  if ((length > FPGA_SPI_MAX_PROTOCOL_PAYLOAD) ||
      ((uint32_t)length + FPGA_SPI_FRAME_HDR_LEN + FPGA_SPI_FRAME_CRC_LEN +
       FPGA_SPI_FRAME_ACK_LEN > FPGA_SPI_MAX_FRAME_LEN))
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

  s_tx_frame[0] = SPI_MAGIC0;
  s_tx_frame[1] = SPI_MAGIC1;
  s_tx_frame[2] = command;
  s_tx_frame[3] = seq;
  s_tx_frame[4] = (uint8_t)length;
  s_tx_frame[5] = (uint8_t)(length >> 8);

  crc = crc32_update(crc, command);
  crc = crc32_update(crc, seq);
  crc = crc32_update(crc, (uint8_t)length);
  crc = crc32_update(crc, (uint8_t)(length >> 8));
  for (uint16_t i = 0U; i < length; ++i)
  {
    uint8_t value = (payload != NULL) ? payload[i] : 0U;
    s_tx_frame[FPGA_SPI_FRAME_HDR_LEN + i] = value;
    crc = crc32_update(crc, value);
  }
  store_le32(&s_tx_frame[FPGA_SPI_FRAME_HDR_LEN + length], ~crc);

  cs_low(ch);
  status = spi_transfer(ch->hspi, s_tx_frame, s_rx_frame, frame_len);
  cs_high(ch);
  if (ch->last_hal_status != NULL)
  {
    *ch->last_hal_status = (uint32_t)status;
  }
  if (status != HAL_OK)
  {
    return status;
  }
  return (s_rx_frame[frame_len - 1U] == SPI_ACK_OK) ? HAL_OK : HAL_ERROR;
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

static int poll_axil_response(fpga_spi_channel_t *ch, uint32_t *data)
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
    return (ch->response_retries < AD9288_RESPONSE_RETRIES) ? 0 : -1;
  }
  if ((response[0] != 0U) || (load_le32(&response[4]) != ch->pending_address))
  {
    return -1;
  }

  *data = load_le32(&response[8]);
  return 1;
}

static HAL_StatusTypeDef axil_read(fpga_spi_channel_t *ch, uint32_t address, uint32_t *data)
{
  int state;
  if (issue_axil_read(ch, address) != HAL_OK)
  {
    return HAL_ERROR;
  }
  do
  {
    state = poll_axil_response(ch, data);
  } while (state == 0);
  return (state > 0) ? HAL_OK : HAL_ERROR;
}

static HAL_StatusTypeDef axil_write(fpga_spi_channel_t *ch,
                                    uint32_t address,
                                    uint32_t data,
                                    uint8_t strobe)
{
  uint32_t ignored = 0U;
  int state;
  if (issue_axil_write(ch, address, data, strobe) != HAL_OK)
  {
    return HAL_ERROR;
  }
  do
  {
    state = poll_axil_response(ch, &ignored);
  } while (state == 0);
  return (state > 0) ? HAL_OK : HAL_ERROR;
}

static fpga_spi_loopback_result_t fail_channel(ad9288_capture_channel_t *channel,
                                               uint32_t error)
{
  *channel->last_error = error;
  *channel->last_result = AD9288_RESULT_FAIL;
  (*channel->fail_count)++;
  g_fpga_spi_hw_fail_mask |= channel->pass_mask;
  g_fpga_spi_hw_pass_mask &= ~channel->pass_mask;
  g_fpga_spi_hw_result = FPGA_SPI_TEST_FAIL;
  return FPGA_SPI_TEST_FAIL;
}

static fpga_spi_loopback_result_t validate_channel_samples(ad9288_capture_channel_t *channel)
{
  int32_t min_v = 127;
  int32_t max_v = -128;
  int64_t sum = 0;
  uint32_t zero_cross = 0U;
  uint32_t flat_run = 1U;
  uint32_t flat_run_max = 1U;
  uint32_t saturation = 0U;
  int8_t prev = (int8_t)channel->samples[0];

  for (uint32_t i = 0U; i < AD9288_SAMPLE_COUNT; ++i)
  {
    int8_t v = (int8_t)channel->samples[i];
    if (v < min_v) min_v = v;
    if (v > max_v) max_v = v;
    sum += v;
    if ((v == 127) || (v == -128))
    {
      saturation++;
    }
    if (i != 0U)
    {
      if (((prev < 0) && (v >= 0)) || ((prev >= 0) && (v < 0)))
      {
        zero_cross++;
      }
      if (v == prev)
      {
        flat_run++;
      }
      else
      {
        if (flat_run > flat_run_max) flat_run_max = flat_run;
        flat_run = 1U;
      }
      prev = v;
    }
  }
  if (flat_run > flat_run_max) flat_run_max = flat_run;

  *channel->min_value = min_v;
  *channel->max_value = max_v;
  *channel->mean_value = (int32_t)(sum / (int64_t)AD9288_SAMPLE_COUNT);
  *channel->range_value = (uint32_t)(max_v - min_v);
  *channel->zero_crossings = zero_cross;
  *channel->flat_run_max = flat_run_max;
  *channel->saturation_count = saturation;

  if (*channel->range_value < AD9288_RANGE_MIN)
  {
    return fail_channel(channel, AD9288_ERR_RANGE);
  }
  if (flat_run_max > (AD9288_SAMPLE_COUNT / 4UL))
  {
    return fail_channel(channel, AD9288_ERR_FLAT);
  }
  if (zero_cross < AD9288_ZERO_CROSS_MIN)
  {
    return fail_channel(channel, AD9288_ERR_ZERO_CROSS);
  }
  if (saturation > AD9288_SAT_MAX)
  {
    return fail_channel(channel, AD9288_ERR_SATURATION);
  }

  *channel->last_error = AD9288_ERR_NONE;
  *channel->last_result = AD9288_RESULT_PASS;
  (*channel->pass_count)++;
  g_fpga_spi_hw_pass_mask |= channel->pass_mask;
  g_fpga_spi_hw_fail_mask &= ~channel->pass_mask;
  return FPGA_SPI_TEST_PASS;
}

static void configure_spi_for_capture(SPI_HandleTypeDef *hspi, volatile uint32_t *last_hal_status)
{
  if (hspi == NULL)
  {
    if (last_hal_status != NULL)
    {
      *last_hal_status = HAL_ERROR;
    }
    return;
  }

  hspi->Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi->Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi->Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_32;
  if (HAL_SPI_Init(hspi) == HAL_OK)
  {
    g_fpga_spi_hw_baud_prescaler = 32U;
  }
  else
  {
    *last_hal_status = HAL_ERROR;
  }
}

static uint32_t bus_to_pass_mask(fpga_axil_bus_id_t bus_id)
{
  switch (bus_id)
  {
    case FPGA_AXIL_BUS_SPI2:
      return FPGA_SPI2_MASK;
    case FPGA_AXIL_BUS_SPI3:
      return FPGA_SPI3_MASK;
    case FPGA_AXIL_BUS_SPI4:
      return FPGA_SPI4_MASK;
    case FPGA_AXIL_BUS_SPI5:
      return FPGA_SPI5_MASK;
    default:
      return 0UL;
  }
}

static void init_loopback_spi(fpga_spi_channel_t *spi,
                              fpga_axil_bus_id_t bus_id,
                              volatile uint32_t *last_hal_status)
{
  fpga_axil_channel_t axil;

  if (fpga_axil_channel_init_bus(&axil, bus_id, last_hal_status) != HAL_OK)
  {
    return;
  }
  spi->hspi = axil.hspi;
  spi->cs_port = axil.cs_port;
  spi->cs_pin = axil.cs_pin;
  spi->seq = 0U;
  spi->pending_seq = 0U;
  spi->pending_cmd = 0U;
  spi->pending_address = 0U;
  spi->response_retries = 0U;
  spi->last_hal_status = last_hal_status;
}

static ad9288_capture_channel_t make_channel_a(fpga_axil_bus_id_t bus_id)
{
  ad9288_capture_channel_t channel = {
    .spi = {NULL, NULL, 0U, 0U, 0U, 0U, 0U, 0U, &g_ad9288_last_hal_status},
    .id_value = AD9288_ID_VALUE,
    .pass_mask = bus_to_pass_mask(bus_id),
    .samples = g_ad9288_capture_samples,
    .capture_count = &g_ad9288_capture_count,
    .capture_seq = &g_ad9288_capture_seq,
    .min_value = &g_ad9288_min,
    .max_value = &g_ad9288_max,
    .mean_value = &g_ad9288_mean,
    .range_value = &g_ad9288_range,
    .zero_crossings = &g_ad9288_zero_crossings,
    .pass_count = &g_ad9288_pass_count,
    .fail_count = &g_ad9288_fail_count,
    .last_result = &g_ad9288_last_result,
    .last_error = &g_ad9288_last_error,
    .last_status = &g_ad9288_last_status,
    .last_capture_status = &g_ad9288_last_capture_status,
    .last_id = &g_ad9288_last_id,
    .last_version = &g_ad9288_last_version,
    .last_capability = &g_ad9288_last_capability,
    .last_frontend = &g_ad9288_last_frontend,
    .last_sample_count = &g_ad9288_last_sample_count,
    .last_drop_count = &g_ad9288_last_drop_count,
    .last_overflow_count = &g_ad9288_last_overflow_count,
    .last_hw_last = &g_ad9288_last_hw_last,
    .last_hw_minmax = &g_ad9288_last_hw_minmax,
    .last_capture_format = &g_ad9288_last_capture_format,
    .last_irq_pending = &g_ad9288_last_irq_pending,
    .last_irq_vector = &g_ad9288_last_irq_vector,
    .last_error_code = &g_ad9288_last_error_code,
    .last_error_info = &g_ad9288_last_error_info,
    .last_word_index = &g_ad9288_last_word_index,
    .flat_run_max = &g_ad9288_flat_run_max,
    .saturation_count = &g_ad9288_saturation_count,
    .last_sample_addr = AD9288_ADC_A_LAST_ADDR,
    .minmax_addr = AD9288_ADC_A_MINMAX_ADDR,
    .frontend_owner = 1U
  };
  init_loopback_spi(&channel.spi, bus_id, &g_ad9288_last_hal_status);
  return channel;
}

static ad9288_capture_channel_t make_channel_b(fpga_axil_bus_id_t bus_id)
{
  ad9288_capture_channel_t channel = {
    .spi = {NULL, NULL, 0U, 0U, 0U, 0U, 0U, 0U, &g_ad9288_b_last_hal_status},
    .id_value = AD9288_ID_VALUE,
    .pass_mask = bus_to_pass_mask(bus_id),
    .samples = g_ad9288_b_capture_samples,
    .capture_count = &g_ad9288_b_capture_count,
    .capture_seq = &g_ad9288_b_capture_seq,
    .min_value = &g_ad9288_b_min,
    .max_value = &g_ad9288_b_max,
    .mean_value = &g_ad9288_b_mean,
    .range_value = &g_ad9288_b_range,
    .zero_crossings = &g_ad9288_b_zero_crossings,
    .pass_count = &g_ad9288_b_pass_count,
    .fail_count = &g_ad9288_b_fail_count,
    .last_result = &g_ad9288_b_last_result,
    .last_error = &g_ad9288_b_last_error,
    .last_status = &g_ad9288_b_last_status,
    .last_capture_status = &g_ad9288_b_last_capture_status,
    .last_id = &g_ad9288_b_last_id,
    .last_version = &g_ad9288_b_last_version,
    .last_capability = &g_ad9288_b_last_capability,
    .last_frontend = &g_ad9288_b_last_frontend,
    .last_sample_count = &g_ad9288_b_last_sample_count,
    .last_drop_count = &g_ad9288_b_last_drop_count,
    .last_overflow_count = &g_ad9288_b_last_overflow_count,
    .last_hw_last = &g_ad9288_b_last_hw_last,
    .last_hw_minmax = &g_ad9288_b_last_hw_minmax,
    .last_capture_format = &g_ad9288_b_last_capture_format,
    .last_irq_pending = &g_ad9288_b_last_irq_pending,
    .last_irq_vector = &g_ad9288_b_last_irq_vector,
    .last_error_code = &g_ad9288_b_last_error_code,
    .last_error_info = &g_ad9288_b_last_error_info,
    .last_word_index = &g_ad9288_b_last_word_index,
    .flat_run_max = &g_ad9288_b_flat_run_max,
    .saturation_count = &g_ad9288_b_saturation_count,
    .last_sample_addr = AD9288_ADC_B_LAST_ADDR,
    .minmax_addr = AD9288_ADC_B_MINMAX_ADDR,
    .frontend_owner = 0U
  };
  init_loopback_spi(&channel.spi, bus_id, &g_ad9288_b_last_hal_status);
  return channel;
}

static void reset_channel_stats(ad9288_capture_channel_t *channel)
{
  cs_high(&channel->spi);
  *channel->capture_count = 0U;
  *channel->capture_seq = 0U;
  *channel->pass_count = 0U;
  *channel->fail_count = 0U;
  *channel->last_result = AD9288_RESULT_IDLE;
  *channel->last_error = AD9288_ERR_NONE;
  *channel->last_status = 0U;
  *channel->last_capture_status = 0U;
  *channel->last_id = 0U;
  *channel->last_version = 0U;
  *channel->last_capability = 0U;
  *channel->last_frontend = 0U;
  *channel->last_sample_count = 0U;
  *channel->last_drop_count = 0U;
  *channel->last_overflow_count = 0U;
  *channel->last_hw_last = 0U;
  *channel->last_hw_minmax = 0U;
  *channel->last_capture_format = 0U;
  *channel->last_irq_pending = 0U;
  *channel->last_irq_vector = 0U;
  *channel->last_error_code = 0U;
  *channel->last_error_info = 0U;
  *channel->last_word_index = 0U;
  *channel->flat_run_max = 0U;
  *channel->saturation_count = 0U;
}

static fpga_spi_loopback_result_t read_static_registers(ad9288_capture_channel_t *channel)
{
  uint32_t data;

  if (axil_read(&channel->spi, AD9288_ID_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_id = data;
  if (data != channel->id_value)
  {
    return fail_channel(channel, AD9288_ERR_ID);
  }

  if (axil_read(&channel->spi, AD9288_VERSION_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_version = data;
  if (data != AD9288_VERSION_VALUE)
  {
    return fail_channel(channel, AD9288_ERR_VERSION);
  }

  if (axil_read(&channel->spi, AD9288_CAPABILITY_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_capability = data;
  if ((data & AD9288_CAPABILITY_MASK) != AD9288_CAPABILITY_MASK)
  {
    return fail_channel(channel, AD9288_ERR_CAPABILITY);
  }

  if (axil_read(&channel->spi, AD9288_CAPTURE_FORMAT_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_capture_format = data;
  if (data != AD9288_CAPTURE_FORMAT_VALUE)
  {
    return fail_channel(channel, AD9288_ERR_CAPTURE_FORMAT);
  }

  return FPGA_SPI_TEST_PASS;
}

static fpga_spi_loopback_result_t scratch_test(ad9288_capture_channel_t *channel)
{
  const uint32_t patterns[2] = {
    0x55AA1234UL ^ channel->pass_mask,
    0xA5A50F0FUL ^ channel->pass_mask
  };
  uint32_t data;

  for (uint32_t i = 0U; i < 2U; ++i)
  {
    if (axil_write(&channel->spi, AD9288_SCRATCH_ADDR, patterns[i], 0xFU) != HAL_OK)
    {
      return fail_channel(channel, AD9288_ERR_SPI);
    }
    if (axil_read(&channel->spi, AD9288_SCRATCH_ADDR, &data) != HAL_OK)
    {
      return fail_channel(channel, AD9288_ERR_SPI);
    }
    if (data != patterns[i])
    {
      return fail_channel(channel, AD9288_ERR_SCRATCH);
    }
  }

  return FPGA_SPI_TEST_PASS;
}

static fpga_spi_loopback_result_t frontend_test(ad9288_capture_channel_t *channel)
{
  uint32_t data;

  if (axil_read(&channel->spi, AD9288_FRONTEND_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_frontend = data;

  return FPGA_SPI_TEST_PASS;
}

static fpga_spi_loopback_result_t enable_and_sample_stats(ad9288_capture_channel_t *channel)
{
  uint32_t data;

  if (axil_write(&channel->spi, AD9288_CONTROL_ADDR, AD9288_CONTROL_ENABLE, 0x1U) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  if (axil_write(&channel->spi, AD9288_CONTROL_ADDR,
                 AD9288_CONTROL_ENABLE | AD9288_CONTROL_CLEAR_OVF, 0x1U) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  if (axil_write(&channel->spi, AD9288_CONTROL_ADDR,
                 AD9288_CONTROL_ENABLE | AD9288_CONTROL_CLEAR_STATS, 0x1U) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }

  tx_thread_sleep(2U);

  if (axil_read(&channel->spi, AD9288_STATUS_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_status = data;

  if (axil_read(&channel->spi, AD9288_SAMPLE_COUNT_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_sample_count = data;
  if (data == 0U)
  {
    return fail_channel(channel, AD9288_ERR_STATS);
  }

  if (axil_write(&channel->spi, AD9288_CONTROL_ADDR,
                 AD9288_CONTROL_ENABLE | AD9288_CONTROL_FREEZE_STATS, 0x1U) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  tx_thread_sleep(1U);
  if (axil_read(&channel->spi, AD9288_SAMPLE_COUNT_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_sample_count = data;
  tx_thread_sleep(1U);
  if (axil_read(&channel->spi, AD9288_SAMPLE_COUNT_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  if (data != *channel->last_sample_count)
  {
    *channel->last_sample_count = data;
    return fail_channel(channel, AD9288_ERR_STATS);
  }
  if (axil_write(&channel->spi, AD9288_CONTROL_ADDR, AD9288_CONTROL_ENABLE, 0x1U) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  tx_thread_sleep(1U);
  if (axil_read(&channel->spi, AD9288_SAMPLE_COUNT_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_sample_count = data;

  if (axil_read(&channel->spi, AD9288_DROP_COUNT_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_drop_count = data;

  if (axil_read(&channel->spi, AD9288_OVERFLOW_COUNT_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_overflow_count = data;

  if (axil_read(&channel->spi, channel->last_sample_addr, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_hw_last = data;

  if (axil_read(&channel->spi, channel->minmax_addr, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_hw_minmax = data;

  return FPGA_SPI_TEST_PASS;
}

static fpga_spi_loopback_result_t prepare_irq(ad9288_capture_channel_t *channel)
{
  uint32_t data;

  if (axil_write(&channel->spi, AD9288_IRQ_ENABLE_ADDR, AD9288_IRQ_TEST_MASK, 0x1U) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  if (axil_write(&channel->spi, AD9288_IRQ_PENDING_ADDR, 0xFFFFFFFFUL, 0xFU) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  if (axil_read(&channel->spi, AD9288_IRQ_PENDING_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_irq_pending = data;

  return FPGA_SPI_TEST_PASS;
}

static fpga_spi_loopback_result_t check_and_clear_irq(ad9288_capture_channel_t *channel)
{
  uint32_t pending;
  uint32_t vector;

  if (axil_read(&channel->spi, AD9288_IRQ_PENDING_ADDR, &pending) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_irq_pending = pending;

  if (axil_read(&channel->spi, AD9288_IRQ_VECTOR_ADDR, &vector) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_irq_vector = vector;

  if (((pending | vector) & AD9288_IRQ_CAPTURE_DONE) == 0U)
  {
    return fail_channel(channel, AD9288_ERR_IRQ);
  }

  if (axil_write(&channel->spi, AD9288_IRQ_PENDING_ADDR, pending, 0xFU) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }

  return FPGA_SPI_TEST_PASS;
}

static fpga_spi_loopback_result_t capture_channel(ad9288_capture_channel_t *channel)
{
  uint32_t data = 0U;
  uint32_t status = 0U;
  uint32_t start_tick;

  if (read_static_registers(channel) != FPGA_SPI_TEST_PASS)
  {
    return FPGA_SPI_TEST_FAIL;
  }
  if (scratch_test(channel) != FPGA_SPI_TEST_PASS)
  {
    return FPGA_SPI_TEST_FAIL;
  }
  if (frontend_test(channel) != FPGA_SPI_TEST_PASS)
  {
    return FPGA_SPI_TEST_FAIL;
  }
  if (enable_and_sample_stats(channel) != FPGA_SPI_TEST_PASS)
  {
    return FPGA_SPI_TEST_FAIL;
  }
  if (prepare_irq(channel) != FPGA_SPI_TEST_PASS)
  {
    return FPGA_SPI_TEST_FAIL;
  }

  if (axil_write(&channel->spi, AD9288_CAPTURE_LENGTH_ADDR, AD9288_SAMPLE_COUNT, 0xFU) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  if (axil_write(&channel->spi, AD9288_CAPTURE_CONTROL_ADDR, AD9288_CAPTURE_CLEAR_DONE, 0x1U) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  if (axil_read(&channel->spi, AD9288_CAPTURE_SEQUENCE_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->capture_seq = data;

  if (axil_write(&channel->spi, AD9288_CAPTURE_CONTROL_ADDR, AD9288_CAPTURE_START, 0x1U) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_START);
  }

  start_tick = HAL_GetTick();
  do
  {
    if (axil_read(&channel->spi, AD9288_CAPTURE_STATUS_ADDR, &status) != HAL_OK)
    {
      return fail_channel(channel, AD9288_ERR_SPI);
    }
    *channel->last_capture_status = status;
    if ((status & AD9288_CAPTURE_DONE_BIT) != 0U)
    {
      break;
    }
  } while ((HAL_GetTick() - start_tick) < 100U);

  if ((status & AD9288_CAPTURE_DONE_BIT) == 0U)
  {
    return fail_channel(channel, AD9288_ERR_TIMEOUT);
  }

  if (axil_read(&channel->spi, AD9288_CAPTURE_SEQUENCE_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->capture_seq = data;
  if (axil_read(&channel->spi, AD9288_CAPTURE_COUNT_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->capture_count = data;
  if (*channel->capture_count != AD9288_SAMPLE_COUNT)
  {
    return fail_channel(channel, AD9288_ERR_COUNT);
  }

  if (axil_read(&channel->spi, AD9288_STATUS_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_status = data;
  if (axil_read(&channel->spi, AD9288_SAMPLE_COUNT_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_sample_count = data;
  if (axil_read(&channel->spi, AD9288_DROP_COUNT_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_drop_count = data;
  if (axil_read(&channel->spi, AD9288_OVERFLOW_COUNT_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_overflow_count = data;
  if (axil_read(&channel->spi, channel->last_sample_addr, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_hw_last = data;
  if (axil_read(&channel->spi, channel->minmax_addr, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_hw_minmax = data;
  if (axil_read(&channel->spi, AD9288_ERROR_CODE_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_error_code = data;
  if (axil_read(&channel->spi, AD9288_ERROR_INFO_ADDR, &data) != HAL_OK)
  {
    return fail_channel(channel, AD9288_ERR_SPI);
  }
  *channel->last_error_info = data;

  if (check_and_clear_irq(channel) != FPGA_SPI_TEST_PASS)
  {
    return FPGA_SPI_TEST_FAIL;
  }

  for (uint32_t word = 0U; word < AD9288_WORD_COUNT; ++word)
  {
    if (axil_read(&channel->spi, AD9288_DATA_ADDR + (word * 4UL), &data) != HAL_OK)
    {
      *channel->last_word_index = word;
      return fail_channel(channel, AD9288_ERR_READBACK);
    }
    channel->samples[word * 4UL + 0UL] = (uint8_t)data;
    channel->samples[word * 4UL + 1UL] = (uint8_t)(data >> 8);
    channel->samples[word * 4UL + 2UL] = (uint8_t)(data >> 16);
    channel->samples[word * 4UL + 3UL] = (uint8_t)(data >> 24);
    *channel->last_word_index = word;
  }

  return validate_channel_samples(channel);
}

void fpga_spi_loopback_init_bus(fpga_axil_bus_id_t channel_a_bus,
                                fpga_axil_bus_id_t channel_b_bus)
{
  ad9288_capture_channel_t channel_a = make_channel_a(channel_a_bus);
  ad9288_capture_channel_t channel_b = make_channel_b(channel_b_bus);
  configure_spi_for_capture(channel_a.spi.hspi, &g_ad9288_last_hal_status);
  configure_spi_for_capture(channel_b.spi.hspi, &g_ad9288_b_last_hal_status);
  reset_channel_stats(&channel_a);
  reset_channel_stats(&channel_b);
  g_fpga_spi_hw_sample_count = 0U;
  g_fpga_spi_hw_result = FPGA_SPI_TEST_IDLE;
  g_fpga_spi_hw_pass_mask = 0U;
  g_fpga_spi_hw_fail_mask = 0U;
}

void fpga_spi_loopback_init(void)
{
  fpga_spi_loopback_init_bus(FPGA_AXIL_BUS_SPI2, FPGA_AXIL_BUS_SPI3);
}

fpga_spi_loopback_result_t fpga_spi_loopback_selftest_bus(fpga_axil_bus_id_t channel_a_bus,
                                                          fpga_axil_bus_id_t channel_b_bus)
{
  static uint32_t last_tick;
  ad9288_capture_channel_t channel_a = make_channel_a(channel_a_bus);
  ad9288_capture_channel_t channel_b = make_channel_b(channel_b_bus);
  uint32_t now = HAL_GetTick();
  fpga_spi_loopback_result_t result_a;
  fpga_spi_loopback_result_t result_b;

  if ((now - last_tick) < 500U)
  {
    return (fpga_spi_loopback_result_t)g_fpga_spi_hw_result;
  }
  last_tick = now;
  g_fpga_spi_hw_sample_count++;
  g_fpga_spi_hw_pass_mask = 0U;
  g_fpga_spi_hw_fail_mask = 0U;

  result_a = capture_channel(&channel_a);
  result_b = capture_channel(&channel_b);
  g_fpga_spi_hw_result = ((result_a == FPGA_SPI_TEST_PASS) &&
                          (result_b == FPGA_SPI_TEST_PASS)) ?
                         FPGA_SPI_TEST_PASS : FPGA_SPI_TEST_FAIL;
  return (fpga_spi_loopback_result_t)g_fpga_spi_hw_result;
}

fpga_spi_loopback_result_t fpga_spi_loopback_selftest(void)
{
  return fpga_spi_loopback_selftest_bus(FPGA_AXIL_BUS_SPI2, FPGA_AXIL_BUS_SPI3);
}

void fpga_spi_gpdma_startup_test_bus(fpga_axil_bus_id_t channel_a_bus,
                                     fpga_axil_bus_id_t channel_b_bus)
{
  g_fpga_spi_gpdma_test_done = 0U;
  g_fpga_spi_gpdma_test_result =
      (uint32_t)fpga_spi_loopback_selftest_bus(channel_a_bus, channel_b_bus);
  g_fpga_spi_gpdma_test_pass_mask = g_fpga_spi_hw_pass_mask;
  g_fpga_spi_gpdma_test_fail_mask = g_fpga_spi_hw_fail_mask;
  g_fpga_spi_gpdma_test_done = 0x47504431UL;
}

void fpga_spi_gpdma_startup_test(void)
{
  fpga_spi_gpdma_startup_test_bus(FPGA_AXIL_BUS_SPI2, FPGA_AXIL_BUS_SPI3);
}
