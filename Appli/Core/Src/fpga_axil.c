/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    fpga_axil.c
  * @brief   AXI-Lite access to FPGA registers over the existing SPI protocol.
  ******************************************************************************
  */
/* USER CODE END Header */

#include "fpga_axil.h"

#include "gpdma.h"
#include "spi.h"
#include "sys.h"
#include <stddef.h>

#define FPGA_AXIL_MAGIC0              0xA5U
#define FPGA_AXIL_MAGIC1              0x5AU
#define FPGA_AXIL_CMD_READ_MAILBOX    0x20U
#define FPGA_AXIL_CMD_WRITE           0x30U
#define FPGA_AXIL_CMD_READ            0x31U
#define FPGA_AXIL_CMD_SCOPE_BLOCK_READ 0x40U
#define FPGA_AXIL_ACK_OK              0x5EU
#define FPGA_AXIL_TIMEOUT_MS          1000U
#define FPGA_AXIL_RSP_LEN             12U
#define FPGA_AXIL_SCOPE_BLOCK_MAX_SAMPLES 128U
#define FPGA_AXIL_SCOPE_BLOCK_RSP_OVERHEAD 12U
#define FPGA_AXIL_RSP_MARKER          0x53U
#define FPGA_AXIL_INTERFRAME_DELAY_US 20U
#define FPGA_AXIL_POLL_DELAY_US       50U
#ifndef FPGA_AXIL_USE_GPDMA
#define FPGA_AXIL_USE_GPDMA           1U
#endif
#define FPGA_AXIL_RESPONSE_RETRIES    100U
/* Transaction-level retry: a transient SPI4 glitch (contact bounce / EMI)
 * either corrupts the command frame (FPGA drops it, mailbox stays empty) or
 * the response header (poll mismatch). Re-issuing the whole transaction with
 * a fresh seq absorbs both. Register accesses are idempotent, so a blind
 * re-issue is safe even when the first write actually landed. */
#define FPGA_AXIL_TXN_RETRIES         2U
#define FPGA_AXIL_TXN_BACKOFF_US      200U
/* On non-final attempts give up polling the mailbox early: if no response
 * showed up after this many polls the command frame was almost certainly
 * lost, and re-issuing beats burning the full poll budget. */
#define FPGA_AXIL_TXN_EARLY_POLLS     40U
#define FPGA_AXIL_MAX_PAYLOAD         (FPGA_AXIL_SCOPE_BLOCK_RSP_OVERHEAD + \
                                       (FPGA_AXIL_SCOPE_BLOCK_MAX_SAMPLES * 2U))
#define FPGA_AXIL_FRAME_HDR_LEN       6U
#define FPGA_AXIL_FRAME_CRC_LEN       4U
#define FPGA_AXIL_FRAME_ACK_LEN       1U
#define FPGA_AXIL_MAX_FRAME_LEN       (FPGA_AXIL_MAX_PAYLOAD + FPGA_AXIL_FRAME_HDR_LEN + \
                                       FPGA_AXIL_FRAME_CRC_LEN + FPGA_AXIL_FRAME_ACK_LEN)

static uint8_t s_tx_frame[FPGA_AXIL_MAX_FRAME_LEN] GPDMA_BUFFER;
static uint8_t s_rx_frame[FPGA_AXIL_MAX_FRAME_LEN] GPDMA_BUFFER;

volatile uint32_t g_fpga_axil_debug[6];
volatile uint32_t g_fpga_axil_error_debug[8];
volatile uint32_t g_fpga_axil_clock_debug[6];
/* Link-quality gauges: retries absorbed vs transactions lost for good. */
volatile uint32_t g_fpga_axil_txn_retry_count;
volatile uint32_t g_fpga_axil_txn_fail_count;

static uint32_t load_le32(const uint8_t *p);

static void capture_error_debug(uint32_t stage, const fpga_axil_channel_t *ch)
{
  const uint8_t *response = &s_rx_frame[FPGA_AXIL_FRAME_HDR_LEN];
  g_fpga_axil_error_debug[0] = stage;
  g_fpga_axil_error_debug[1] = ((uint32_t)ch->pending_cmd << 24) |
                               ((uint32_t)ch->pending_seq << 16) |
                               (ch->response_retries & 0xFFFFUL);
  g_fpga_axil_error_debug[2] = load_le32(&response[0]);
  g_fpga_axil_error_debug[3] = load_le32(&response[4]);
  g_fpga_axil_error_debug[4] = load_le32(&response[8]);
  g_fpga_axil_error_debug[5] = g_fpga_axil_debug[2];
  g_fpga_axil_error_debug[6] = g_fpga_axil_debug[0];
  g_fpga_axil_error_debug[7] = g_fpga_axil_debug[1];
}

static HAL_StatusTypeDef configure_spi_kernel_clocks(void)
{
  static uint8_t configured;
  RCC_PeriphCLKInitTypeDef clock = {0};

  if (configured != 0U)
  {
    return HAL_OK;
  }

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
    return HAL_ERROR;
  }

  configured = 1U;
  return HAL_OK;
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

static void cs_high(const fpga_axil_channel_t *ch)
{
  HAL_GPIO_WritePin(ch->cs_port, ch->cs_pin, GPIO_PIN_SET);
}

static void cs_low(const fpga_axil_channel_t *ch)
{
  HAL_GPIO_WritePin(ch->cs_port, ch->cs_pin, GPIO_PIN_RESET);
}

static uint8_t next_seq(fpga_axil_channel_t *ch)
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
#if FPGA_AXIL_USE_GPDMA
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
    if ((HAL_GetTick() - start) >= FPGA_AXIL_TIMEOUT_MS)
    {
      (void)HAL_SPI_Abort(hspi);
      return HAL_TIMEOUT;
    }
  }

  gpdma_complete_rx_buffer(rx, length);
  return (HAL_SPI_GetError(hspi) == HAL_SPI_ERROR_NONE) ? HAL_OK : HAL_ERROR;
#else
  return HAL_SPI_TransmitReceive(hspi, tx, rx, length, FPGA_AXIL_TIMEOUT_MS);
#endif
}

static HAL_StatusTypeDef transfer_frame(fpga_axil_channel_t *ch,
                                        uint8_t command,
                                        uint8_t seq,
                                        const uint8_t *payload,
                                        uint16_t length,
                                        uint8_t require_tail_ack)
{
  uint32_t crc = 0xFFFFFFFFUL;
  uint16_t frame_len;
  HAL_StatusTypeDef status;

  if ((length > FPGA_AXIL_MAX_PAYLOAD) ||
      ((uint32_t)length + FPGA_AXIL_FRAME_HDR_LEN + FPGA_AXIL_FRAME_CRC_LEN +
       FPGA_AXIL_FRAME_ACK_LEN > FPGA_AXIL_MAX_FRAME_LEN))
  {
    return HAL_ERROR;
  }

  frame_len = (uint16_t)(FPGA_AXIL_FRAME_HDR_LEN + length +
                         FPGA_AXIL_FRAME_CRC_LEN + FPGA_AXIL_FRAME_ACK_LEN);
  for (uint16_t i = 0U; i < frame_len; ++i)
  {
    s_tx_frame[i] = 0U;
    s_rx_frame[i] = 0U;
  }

  s_tx_frame[0] = FPGA_AXIL_MAGIC0;
  s_tx_frame[1] = FPGA_AXIL_MAGIC1;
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
    s_tx_frame[FPGA_AXIL_FRAME_HDR_LEN + i] = value;
    crc = crc32_update(crc, value);
  }
  store_le32(&s_tx_frame[FPGA_AXIL_FRAME_HDR_LEN + length], ~crc);

  cs_low(ch);
  status = spi_transfer(ch->hspi, s_tx_frame, s_rx_frame, frame_len);
  cs_high(ch);
  sys_delay_us(FPGA_AXIL_INTERFRAME_DELAY_US);
  g_fpga_axil_debug[0] = frame_len;
  g_fpga_axil_debug[1] = (uint32_t)status;
  g_fpga_axil_debug[2] = s_rx_frame[frame_len - 1U];
  g_fpga_axil_debug[3] = load_le32(&s_rx_frame[0]);
  g_fpga_axil_debug[4] = load_le32(&s_rx_frame[4]);
  g_fpga_axil_debug[5] = load_le32(&s_rx_frame[8]);
  if (ch->last_hal_status != NULL)
  {
    *ch->last_hal_status = (uint32_t)status;
  }
  if (status != HAL_OK)
  {
    return status;
  }
  if ((require_tail_ack != 0U) && (s_rx_frame[frame_len - 1U] != FPGA_AXIL_ACK_OK))
  {
    return HAL_ERROR;
  }
  return HAL_OK;
}

static HAL_StatusTypeDef issue_write(fpga_axil_channel_t *ch,
                                     uint32_t address,
                                     uint32_t data,
                                     uint8_t strobe)
{
  uint8_t payload[12];
  store_le32(&payload[0], address);
  store_le32(&payload[4], data);
  store_le32(&payload[8], strobe & 0x0FU);
  ch->pending_cmd = FPGA_AXIL_CMD_WRITE;
  ch->pending_seq = next_seq(ch);
  ch->pending_address = address;
  ch->response_retries = 0U;
  return transfer_frame(ch, ch->pending_cmd, ch->pending_seq, payload, sizeof(payload), 0U);
}

static HAL_StatusTypeDef issue_read(fpga_axil_channel_t *ch, uint32_t address)
{
  uint8_t payload[4];
  store_le32(payload, address);
  ch->pending_cmd = FPGA_AXIL_CMD_READ;
  ch->pending_seq = next_seq(ch);
  ch->pending_address = address;
  ch->response_retries = 0U;
  return transfer_frame(ch, ch->pending_cmd, ch->pending_seq, payload, sizeof(payload), 0U);
}

static HAL_StatusTypeDef issue_scope_block_read(fpga_axil_channel_t *ch,
                                                uint32_t read_addr_reg,
                                                uint32_t data_a_reg,
                                                uint32_t data_b_reg,
                                                uint32_t start_index,
                                                uint32_t count)
{
  uint8_t payload[20];
  store_le32(&payload[0], read_addr_reg);
  store_le32(&payload[4], data_a_reg);
  store_le32(&payload[8], data_b_reg);
  store_le32(&payload[12], start_index);
  store_le32(&payload[16], count);
  ch->pending_cmd = FPGA_AXIL_CMD_SCOPE_BLOCK_READ;
  ch->pending_seq = next_seq(ch);
  ch->pending_address = start_index;
  ch->response_retries = 0U;
  return transfer_frame(ch, ch->pending_cmd, ch->pending_seq, payload, sizeof(payload), 0U);
}

static int poll_response(fpga_axil_channel_t *ch, uint32_t *data)
{
  const uint8_t *response;

  if (transfer_frame(ch, FPGA_AXIL_CMD_READ_MAILBOX, next_seq(ch), NULL,
                     FPGA_AXIL_RSP_LEN, 0U) != HAL_OK)
  {
    return -1;
  }

  response = &s_rx_frame[FPGA_AXIL_FRAME_HDR_LEN];
  if ((response[3] != FPGA_AXIL_RSP_MARKER) ||
      (response[2] != ch->pending_seq) ||
      (response[1] != ch->pending_cmd))
  {
    ch->response_retries++;
    capture_error_debug(0x1001U, ch);
    sys_delay_us(FPGA_AXIL_POLL_DELAY_US);
    return (ch->response_retries < FPGA_AXIL_RESPONSE_RETRIES) ? 0 : -1;
  }
  if ((response[0] != 0U) || (load_le32(&response[4]) != ch->pending_address))
  {
    capture_error_debug(0x1002U, ch);
    return -1;
  }

  *data = load_le32(&response[8]);
  return 1;
}

static int poll_scope_block_response(fpga_axil_channel_t *ch,
                                     uint32_t start_index,
                                     uint32_t count,
                                     uint8_t *samples_a,
                                     uint8_t *samples_b)
{
  const uint8_t *response;
  uint16_t response_len;

  response_len = (uint16_t)(FPGA_AXIL_SCOPE_BLOCK_RSP_OVERHEAD + (count * 2U));
  if (transfer_frame(ch, FPGA_AXIL_CMD_READ_MAILBOX, next_seq(ch), NULL,
                     response_len, 0U) != HAL_OK)
  {
    return -1;
  }

  response = &s_rx_frame[FPGA_AXIL_FRAME_HDR_LEN];
  if ((response[3] != FPGA_AXIL_RSP_MARKER) ||
      (response[2] != ch->pending_seq) ||
      (response[1] != ch->pending_cmd))
  {
    ch->response_retries++;
    capture_error_debug(0x2001U, ch);
    sys_delay_us(FPGA_AXIL_POLL_DELAY_US);
    return (ch->response_retries < FPGA_AXIL_RESPONSE_RETRIES) ? 0 : -1;
  }
  if ((response[0] != 0U) ||
      (load_le32(&response[4]) != start_index) ||
      (load_le32(&response[8]) != count))
  {
    capture_error_debug(0x2002U, ch);
    return -1;
  }

  for (uint32_t i = 0U; i < count; ++i)
  {
    samples_a[i] = response[FPGA_AXIL_SCOPE_BLOCK_RSP_OVERHEAD + (i * 2U)];
    samples_b[i] = response[FPGA_AXIL_SCOPE_BLOCK_RSP_OVERHEAD + (i * 2U) + 1U];
  }
  return 1;
}

void fpga_axil_channel_init(fpga_axil_channel_t *ch,
                            SPI_HandleTypeDef *hspi,
                            GPIO_TypeDef *cs_port,
                            uint16_t cs_pin,
                            volatile uint32_t *last_hal_status)
{
  ch->hspi = hspi;
  ch->cs_port = cs_port;
  ch->cs_pin = cs_pin;
  ch->seq = 0U;
  ch->pending_seq = 0U;
  ch->pending_cmd = 0U;
  ch->pending_address = 0U;
  ch->response_retries = 0U;
  ch->last_hal_status = last_hal_status;
  cs_high(ch);
}

static HAL_StatusTypeDef resolve_bus(fpga_axil_bus_id_t bus_id,
                                     SPI_HandleTypeDef **hspi,
                                     GPIO_TypeDef **cs_port,
                                     uint16_t *cs_pin)
{
  if ((hspi == NULL) || (cs_port == NULL) || (cs_pin == NULL))
  {
    return HAL_ERROR;
  }

  switch (bus_id)
  {
    case FPGA_AXIL_BUS_SPI2:
      *hspi = &hspi2;
      *cs_port = FPGA_AXIL_SPI2_CS_PORT;
      *cs_pin = FPGA_AXIL_SPI2_CS_PIN;
      return HAL_OK;
    case FPGA_AXIL_BUS_SPI3:
      *hspi = &hspi3;
      *cs_port = FPGA_AXIL_SPI3_CS_PORT;
      *cs_pin = FPGA_AXIL_SPI3_CS_PIN;
      return HAL_OK;
    case FPGA_AXIL_BUS_SPI4:
      *hspi = &hspi4;
      *cs_port = FPGA_AXIL_SPI4_CS_PORT;
      *cs_pin = FPGA_AXIL_SPI4_CS_PIN;
      return HAL_OK;
    case FPGA_AXIL_BUS_SPI5:
      *hspi = &hspi5;
      *cs_port = FPGA_AXIL_SPI5_CS_PORT;
      *cs_pin = FPGA_AXIL_SPI5_CS_PIN;
      return HAL_OK;
    default:
      return HAL_ERROR;
  }
}

HAL_StatusTypeDef fpga_axil_configure_spi(SPI_HandleTypeDef *hspi,
                                          volatile uint32_t *last_hal_status)
{
  if (configure_spi_kernel_clocks() != HAL_OK)
  {
    if (last_hal_status != NULL)
    {
      *last_hal_status = HAL_ERROR;
    }
    return HAL_ERROR;
  }

  hspi->Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi->Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi->Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_4;
  if (HAL_SPI_Init(hspi) == HAL_OK)
  {
    g_fpga_axil_clock_debug[0] = HAL_RCCEx_GetPLL2CLKFreq();
    g_fpga_axil_clock_debug[1] = HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_SPI2);
    g_fpga_axil_clock_debug[2] = HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_SPI3);
    g_fpga_axil_clock_debug[3] = HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_SPI4);
    g_fpga_axil_clock_debug[4] = HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_SPI5);
    g_fpga_axil_clock_debug[5] = (uint32_t)SystemCoreClock;
    if (last_hal_status != NULL)
    {
      *last_hal_status = HAL_OK;
    }
    return HAL_OK;
  }
  if (last_hal_status != NULL)
  {
    *last_hal_status = HAL_ERROR;
  }
  return HAL_ERROR;
}

HAL_StatusTypeDef fpga_axil_channel_init_bus(fpga_axil_channel_t *ch,
                                             fpga_axil_bus_id_t bus_id,
                                             volatile uint32_t *last_hal_status)
{
  SPI_HandleTypeDef *hspi;
  GPIO_TypeDef *cs_port;
  uint16_t cs_pin;

  if ((ch == NULL) ||
      (resolve_bus(bus_id, &hspi, &cs_port, &cs_pin) != HAL_OK) ||
      (fpga_axil_configure_spi(hspi, last_hal_status) != HAL_OK))
  {
    return HAL_ERROR;
  }

  fpga_axil_channel_init(ch, hspi, cs_port, cs_pin, last_hal_status);
  return HAL_OK;
}

HAL_StatusTypeDef fpga_axil_read32(fpga_axil_channel_t *ch,
                                   uint32_t address,
                                   uint32_t *data)
{
  for (uint32_t attempt = 0U; attempt <= FPGA_AXIL_TXN_RETRIES; ++attempt)
  {
    int state;
    uint32_t poll_budget = (attempt < FPGA_AXIL_TXN_RETRIES) ?
                           FPGA_AXIL_TXN_EARLY_POLLS : FPGA_AXIL_RESPONSE_RETRIES;
    if (attempt != 0U)
    {
      g_fpga_axil_txn_retry_count++;
      sys_delay_us(FPGA_AXIL_TXN_BACKOFF_US);
    }
    if (issue_read(ch, address) != HAL_OK)
    {
      continue;
    }
    do
    {
      state = poll_response(ch, data);
    } while ((state == 0) && (ch->response_retries < poll_budget));
    if (state > 0)
    {
      return HAL_OK;
    }
  }
  g_fpga_axil_txn_fail_count++;
  return HAL_ERROR;
}

HAL_StatusTypeDef fpga_axil_write32(fpga_axil_channel_t *ch,
                                    uint32_t address,
                                    uint32_t data,
                                    uint8_t strobe)
{
  uint32_t ignored = 0U;
  for (uint32_t attempt = 0U; attempt <= FPGA_AXIL_TXN_RETRIES; ++attempt)
  {
    int state;
    uint32_t poll_budget = (attempt < FPGA_AXIL_TXN_RETRIES) ?
                           FPGA_AXIL_TXN_EARLY_POLLS : FPGA_AXIL_RESPONSE_RETRIES;
    if (attempt != 0U)
    {
      g_fpga_axil_txn_retry_count++;
      sys_delay_us(FPGA_AXIL_TXN_BACKOFF_US);
    }
    if (issue_write(ch, address, data, strobe) != HAL_OK)
    {
      continue;
    }
    do
    {
      state = poll_response(ch, &ignored);
    } while ((state == 0) && (ch->response_retries < poll_budget));
    if (state > 0)
    {
      return HAL_OK;
    }
  }
  g_fpga_axil_txn_fail_count++;
  return HAL_ERROR;
}

HAL_StatusTypeDef fpga_axil_scope_read_block(fpga_axil_channel_t *ch,
                                             uint32_t read_addr_reg,
                                             uint32_t data_a_reg,
                                             uint32_t data_b_reg,
                                             uint32_t start_index,
                                             uint32_t count,
                                             uint8_t *samples_a,
                                             uint8_t *samples_b)
{
  int state;

  if ((ch == NULL) || (samples_a == NULL) || (samples_b == NULL) ||
      (count == 0U) || (count > FPGA_AXIL_SCOPE_BLOCK_MAX_SAMPLES))
  {
    return HAL_ERROR;
  }

  for (uint32_t attempt = 0U; attempt <= FPGA_AXIL_TXN_RETRIES; ++attempt)
  {
    uint32_t poll_budget = (attempt < FPGA_AXIL_TXN_RETRIES) ?
                           FPGA_AXIL_TXN_EARLY_POLLS : FPGA_AXIL_RESPONSE_RETRIES;
    if (attempt != 0U)
    {
      g_fpga_axil_txn_retry_count++;
      sys_delay_us(FPGA_AXIL_TXN_BACKOFF_US);
    }
    if (issue_scope_block_read(ch, read_addr_reg, data_a_reg, data_b_reg,
                               start_index, count) != HAL_OK)
    {
      continue;
    }
    do
    {
      state = poll_scope_block_response(ch, start_index, count, samples_a, samples_b);
    } while ((state == 0) && (ch->response_retries < poll_budget));
    if (state > 0)
    {
      return HAL_OK;
    }
  }
  g_fpga_axil_txn_fail_count++;
  return HAL_ERROR;
}
