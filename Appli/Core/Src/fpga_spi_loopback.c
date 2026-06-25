/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    fpga_spi_loopback.c
  * @brief   AD9288 channel-A capture validation over FPGA SPI2 AXI-Lite.
  ******************************************************************************
  */
/* USER CODE END Header */

#include "fpga_spi_loopback.h"

#include "gpio.h"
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
#define AD9288_CTRL_ADDR        (AD9288_BASE_ADDR + 0x0004UL)
#define AD9288_STATUS_ADDR      (AD9288_BASE_ADDR + 0x0008UL)
#define AD9288_SEQ_ADDR         (AD9288_BASE_ADDR + 0x000CUL)
#define AD9288_COUNT_ADDR       (AD9288_BASE_ADDR + 0x0010UL)
#define AD9288_DATA_ADDR        (AD9288_BASE_ADDR + 0x1000UL)
#define AD9288_ID_VALUE         0x41393238UL
#define AD9288_SAMPLE_COUNT     4096UL
#define AD9288_WORD_COUNT       (AD9288_SAMPLE_COUNT / 4UL)
#define AD9288_RANGE_MIN        24
#define AD9288_ZERO_CROSS_MIN   2UL
#define AD9288_SAT_MAX          (AD9288_SAMPLE_COUNT / 5UL)
#define AD9288_RESPONSE_RETRIES 100U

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
} fpga_spi_channel_t;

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
  AD9288_ERR_SATURATION = 10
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
volatile uint32_t g_ad9288_last_id;
volatile uint32_t g_ad9288_last_hal_status;
volatile uint32_t g_ad9288_last_word_index;
volatile uint32_t g_ad9288_flat_run_max;
volatile uint32_t g_ad9288_saturation_count;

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
  g_ad9288_last_hal_status = (uint32_t)status;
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

static fpga_spi_loopback_result_t fail_test(uint32_t error)
{
  g_ad9288_last_error = error;
  g_ad9288_last_result = AD9288_RESULT_FAIL;
  g_ad9288_fail_count++;
  g_fpga_spi_hw_fail_mask = 1U;
  g_fpga_spi_hw_pass_mask = 0U;
  g_fpga_spi_hw_result = FPGA_SPI_TEST_FAIL;
  return FPGA_SPI_TEST_FAIL;
}

static fpga_spi_loopback_result_t validate_samples(void)
{
  int32_t min_v = 127;
  int32_t max_v = -128;
  int64_t sum = 0;
  uint32_t zero_cross = 0U;
  uint32_t flat_run = 1U;
  uint32_t flat_run_max = 1U;
  uint32_t saturation = 0U;
  int8_t prev = (int8_t)g_ad9288_capture_samples[0];

  for (uint32_t i = 0U; i < AD9288_SAMPLE_COUNT; ++i)
  {
    int8_t v = (int8_t)g_ad9288_capture_samples[i];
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

  g_ad9288_min = min_v;
  g_ad9288_max = max_v;
  g_ad9288_mean = (int32_t)(sum / (int64_t)AD9288_SAMPLE_COUNT);
  g_ad9288_range = (uint32_t)(max_v - min_v);
  g_ad9288_zero_crossings = zero_cross;
  g_ad9288_flat_run_max = flat_run_max;
  g_ad9288_saturation_count = saturation;

  if (g_ad9288_range < AD9288_RANGE_MIN)
  {
    return fail_test(AD9288_ERR_RANGE);
  }
  if (flat_run_max > (AD9288_SAMPLE_COUNT / 4UL))
  {
    return fail_test(AD9288_ERR_FLAT);
  }
  if (zero_cross < AD9288_ZERO_CROSS_MIN)
  {
    return fail_test(AD9288_ERR_ZERO_CROSS);
  }
  if (saturation > AD9288_SAT_MAX)
  {
    return fail_test(AD9288_ERR_SATURATION);
  }

  g_ad9288_last_error = AD9288_ERR_NONE;
  g_ad9288_last_result = AD9288_RESULT_PASS;
  g_ad9288_pass_count++;
  g_fpga_spi_hw_pass_mask = 1U;
  g_fpga_spi_hw_fail_mask = 0U;
  g_fpga_spi_hw_result = FPGA_SPI_TEST_PASS;
  return FPGA_SPI_TEST_PASS;
}

static void configure_spi2_for_capture(void)
{
  hspi2.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi2.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi2.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_32;
  if (HAL_SPI_Init(&hspi2) == HAL_OK)
  {
    g_fpga_spi_hw_baud_prescaler = 32U;
  }
  else
  {
    g_ad9288_last_hal_status = HAL_ERROR;
  }
}

void fpga_spi_loopback_init(void)
{
  configure_spi2_for_capture();
  cs_high(&(fpga_spi_channel_t){&hspi2, GPIOC, GPIO_PIN_1, 0U, 0U, 0U, 0U, 0U});
  g_ad9288_capture_count = 0U;
  g_ad9288_capture_seq = 0U;
  g_ad9288_pass_count = 0U;
  g_ad9288_fail_count = 0U;
  g_ad9288_last_result = AD9288_RESULT_IDLE;
  g_ad9288_last_error = AD9288_ERR_NONE;
  g_fpga_spi_hw_sample_count = 0U;
  g_fpga_spi_hw_result = FPGA_SPI_TEST_IDLE;
  g_fpga_spi_hw_pass_mask = 0U;
  g_fpga_spi_hw_fail_mask = 0U;
}

fpga_spi_loopback_result_t fpga_spi_loopback_selftest(void)
{
  static uint32_t last_tick;
  fpga_spi_channel_t ch = {&hspi2, GPIOC, GPIO_PIN_1, 0U, 0U, 0U, 0U, 0U};
  uint32_t now = HAL_GetTick();
  uint32_t data = 0U;
  uint32_t status = 0U;
  uint32_t start_tick;

  if ((now - last_tick) < 500U)
  {
    return (fpga_spi_loopback_result_t)g_fpga_spi_hw_result;
  }
  last_tick = now;
  g_fpga_spi_hw_sample_count++;

  if (axil_read(&ch, AD9288_ID_ADDR, &data) != HAL_OK)
  {
    return fail_test(AD9288_ERR_SPI);
  }
  g_ad9288_last_id = data;
  if (data != AD9288_ID_VALUE)
  {
    return fail_test(AD9288_ERR_ID);
  }

  if (axil_write(&ch, AD9288_CTRL_ADDR, 0x00000001UL, 0x1U) != HAL_OK)
  {
    return fail_test(AD9288_ERR_START);
  }

  start_tick = HAL_GetTick();
  do
  {
    if (axil_read(&ch, AD9288_STATUS_ADDR, &status) != HAL_OK)
    {
      return fail_test(AD9288_ERR_SPI);
    }
    g_ad9288_last_status = status;
    if ((status & (1UL << 2)) != 0U)
    {
      break;
    }
  } while ((HAL_GetTick() - start_tick) < 50U);

  if ((status & (1UL << 2)) == 0U)
  {
    return fail_test(AD9288_ERR_TIMEOUT);
  }

  if (axil_read(&ch, AD9288_SEQ_ADDR, &data) != HAL_OK)
  {
    return fail_test(AD9288_ERR_SPI);
  }
  g_ad9288_capture_seq = data;
  if (axil_read(&ch, AD9288_COUNT_ADDR, &data) != HAL_OK)
  {
    return fail_test(AD9288_ERR_SPI);
  }
  g_ad9288_capture_count = data;
  if (g_ad9288_capture_count != AD9288_SAMPLE_COUNT)
  {
    return fail_test(AD9288_ERR_COUNT);
  }

  for (uint32_t word = 0U; word < AD9288_WORD_COUNT; ++word)
  {
    if (axil_read(&ch, AD9288_DATA_ADDR + (word * 4UL), &data) != HAL_OK)
    {
      g_ad9288_last_word_index = word;
      return fail_test(AD9288_ERR_READBACK);
    }
    g_ad9288_capture_samples[word * 4UL + 0UL] = (uint8_t)data;
    g_ad9288_capture_samples[word * 4UL + 1UL] = (uint8_t)(data >> 8);
    g_ad9288_capture_samples[word * 4UL + 2UL] = (uint8_t)(data >> 16);
    g_ad9288_capture_samples[word * 4UL + 3UL] = (uint8_t)(data >> 24);
    g_ad9288_last_word_index = word;
  }

  return validate_samples();
}

void fpga_spi_gpdma_startup_test(void)
{
  g_fpga_spi_gpdma_test_done = 0U;
  g_fpga_spi_gpdma_test_result = (uint32_t)fpga_spi_loopback_selftest();
  g_fpga_spi_gpdma_test_pass_mask = g_fpga_spi_hw_pass_mask;
  g_fpga_spi_gpdma_test_fail_mask = g_fpga_spi_hw_fail_mask;
  g_fpga_spi_gpdma_test_done = 0x47504431UL;
}
