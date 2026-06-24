#include "fpga_spi_test.h"

#include "gpio.h"
#include "spi.h"
#include <stddef.h>

#define ITEM_STATUS       (1UL << 0)
#define ITEM_CORE_ID      (1UL << 1)
#define ITEM_SCRATCH      (1UL << 2)
#define ITEM_BRAM         (1UL << 3)
#define ITEM_BAD_CRC      (1UL << 4)
#define ITEM_RECOVERY     (1UL << 5)
#define ITEM_ALL          ((1UL << 6) - 1UL)

#define SPI_MAGIC0        0xA5U
#define SPI_MAGIC1        0x5AU
#define CMD_READ_STATUS   0x04U
#define CMD_READ_MAILBOX  0x20U
#define CMD_AXIL_WRITE    0x30U
#define CMD_AXIL_READ     0x31U
#define ACK_OK            0x5EU
#define ACK_ERROR         0xE1U
#define RESPONSE_MARKER   0x53U
#define AXI_OKAY          0x00U

#define FRAME_HEADER_SIZE 6U
#define FRAME_CRC_SIZE    4U
#define FRAME_ACK_SIZE    1U
#define MAX_PAYLOAD_SIZE  64U
#define MAX_FRAME_SIZE    (FRAME_HEADER_SIZE + MAX_PAYLOAD_SIZE + FRAME_CRC_SIZE + FRAME_ACK_SIZE)
#define STATUS_SIZE       32U
#define AXI_RESPONSE_SIZE 12U
#define SPI_TIMEOUT_MS    1000U
#define RESPONSE_RETRIES  100U

#define CORE_ID_ADDRESS   0x00000000UL
#define SCRATCH_ADDRESS   0x0000000CUL
#define CORE_ID_VALUE     0x41584954UL

typedef struct
{
  uint32_t index;
  SPI_HandleTypeDef *spi;
  GPIO_TypeDef *cs_port;
  uint16_t cs_pin;
  uint32_t mask;
  uint32_t bram_base;
  uint32_t salt;
  uint8_t sequence;
  uint8_t pending_sequence;
  uint8_t pending_command;
  uint32_t pending_address;
} test_channel_t;

volatile uint32_t g_fpga_spi_test_result;
volatile uint32_t g_fpga_spi_test_pass_mask;
volatile uint32_t g_fpga_spi_test_fail_mask;
volatile uint32_t g_fpga_spi_test_words = FPGA_SPI_TEST_WORDS;
volatile uint32_t g_fpga_spi_test_elapsed_ms;
volatile uint32_t g_fpga_spi5_forward_probe_sent;
volatile uint32_t g_fpga_spi5_forward_probe_ack;
volatile uint32_t g_fpga_spi5_pin_diag[4];
volatile fpga_spi_test_channel_result_t
    g_fpga_spi_test_channel[FPGA_SPI_TEST_CHANNELS];
volatile uint8_t
    g_fpga_spi_test_last_tx[FPGA_SPI_TEST_CHANNELS][FPGA_SPI_TEST_LAST_FRAME_BYTES];
volatile uint8_t
    g_fpga_spi_test_last_rx[FPGA_SPI_TEST_CHANNELS][FPGA_SPI_TEST_LAST_FRAME_BYTES];

static uint8_t tx_frame[MAX_FRAME_SIZE];
static uint8_t rx_frame[MAX_FRAME_SIZE];

void fpga_spi5_pin_diagnostic(void)
{
  GPIO_InitTypeDef gpio = {0};

  HAL_SPI_DeInit(&hspi5);
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();

  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_15, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOH, GPIO_PIN_7, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOH, GPIO_PIN_6, GPIO_PIN_SET);

  gpio.Pin = GPIO_PIN_15;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &gpio);

  gpio.Pin = GPIO_PIN_6 | GPIO_PIN_7;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOH, &gpio);

  gpio.Pin = GPIO_PIN_8;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOH, &gpio);

  HAL_Delay(1U);
  g_fpga_spi5_pin_diag[0] = HAL_GPIO_ReadPin(GPIOH, GPIO_PIN_8);

  HAL_GPIO_WritePin(GPIOH, GPIO_PIN_6, GPIO_PIN_RESET);
  HAL_Delay(1U);
  g_fpga_spi5_pin_diag[1] = HAL_GPIO_ReadPin(GPIOH, GPIO_PIN_8);

  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_15, GPIO_PIN_SET);
  HAL_Delay(1U);
  g_fpga_spi5_pin_diag[2] = HAL_GPIO_ReadPin(GPIOH, GPIO_PIN_8);

  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_15, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOH, GPIO_PIN_7, GPIO_PIN_SET);
  HAL_Delay(1U);
  g_fpga_spi5_pin_diag[3] = HAL_GPIO_ReadPin(GPIOH, GPIO_PIN_8);

  HAL_GPIO_WritePin(GPIOH, GPIO_PIN_6, GPIO_PIN_SET);
}

static uint32_t load_le32(const uint8_t *data)
{
  return ((uint32_t)data[0]) |
         ((uint32_t)data[1] << 8) |
         ((uint32_t)data[2] << 16) |
         ((uint32_t)data[3] << 24);
}

static void store_le32(uint8_t *data, uint32_t value)
{
  data[0] = (uint8_t)value;
  data[1] = (uint8_t)(value >> 8);
  data[2] = (uint8_t)(value >> 16);
  data[3] = (uint8_t)(value >> 24);
}

static uint32_t crc32_byte(uint32_t crc, uint8_t data)
{
  crc ^= data;
  for (uint32_t bit = 0U; bit < 8U; bit++)
  {
    crc = ((crc & 1U) != 0U) ? ((crc >> 1) ^ 0xEDB88320UL) : (crc >> 1);
  }
  return crc;
}

static uint32_t test_pattern(uint32_t word, uint32_t salt)
{
  uint32_t value = word ^ salt ^ 0xA5A55A5AUL;
  value ^= value << 13;
  value ^= value >> 17;
  value ^= value << 5;
  return value;
}

static uint8_t next_sequence(test_channel_t *channel)
{
  uint8_t sequence = channel->sequence;
  channel->sequence++;
  return sequence;
}

static void set_phase(test_channel_t *channel, fpga_spi_test_phase_t phase)
{
  g_fpga_spi_test_channel[channel->index].phase = (uint32_t)phase;
}

static int fail(test_channel_t *channel, uint32_t item, uint32_t index,
                uint32_t expected, uint32_t actual)
{
  volatile fpga_spi_test_channel_result_t *result =
      &g_fpga_spi_test_channel[channel->index];

  if (result->first_mismatch == 0xFFFFFFFFUL)
  {
    result->first_mismatch = index;
    result->expected = expected;
    result->actual = actual;
  }
  result->failed_item = item;
  result->phase = FPGA_SPI_TEST_PHASE_FAIL;
  return 0;
}

static HAL_StatusTypeDef transfer(test_channel_t *channel,
                                  uint8_t command,
                                  uint8_t sequence,
                                  const uint8_t *payload,
                                  uint16_t payload_length,
                                  uint8_t corrupt_crc,
                                  uint8_t *ack)
{
  volatile fpga_spi_test_channel_result_t *result =
      &g_fpga_spi_test_channel[channel->index];
  uint32_t crc = 0xFFFFFFFFUL;
  uint16_t frame_length;

  if (payload_length > MAX_PAYLOAD_SIZE)
  {
    return HAL_ERROR;
  }

  frame_length = FRAME_HEADER_SIZE + payload_length + FRAME_CRC_SIZE + FRAME_ACK_SIZE;
  for (uint16_t i = 0U; i < frame_length; i++)
  {
    tx_frame[i] = 0U;
    rx_frame[i] = 0U;
  }

  tx_frame[0] = SPI_MAGIC0;
  tx_frame[1] = SPI_MAGIC1;
  tx_frame[2] = command;
  tx_frame[3] = sequence;
  tx_frame[4] = (uint8_t)payload_length;
  tx_frame[5] = (uint8_t)(payload_length >> 8);

  crc = crc32_byte(crc, command);
  crc = crc32_byte(crc, sequence);
  crc = crc32_byte(crc, tx_frame[4]);
  crc = crc32_byte(crc, tx_frame[5]);
  for (uint16_t i = 0U; i < payload_length; i++)
  {
    tx_frame[FRAME_HEADER_SIZE + i] = (payload != NULL) ? payload[i] : 0U;
    crc = crc32_byte(crc, tx_frame[FRAME_HEADER_SIZE + i]);
  }
  store_le32(&tx_frame[FRAME_HEADER_SIZE + payload_length], ~crc);
  if (corrupt_crc != 0U)
  {
    tx_frame[FRAME_HEADER_SIZE + payload_length] ^= 1U;
  }

  HAL_GPIO_WritePin(channel->cs_port, channel->cs_pin, GPIO_PIN_RESET);
  HAL_StatusTypeDef status = HAL_SPI_TransmitReceive(
      channel->spi, tx_frame, rx_frame, frame_length, SPI_TIMEOUT_MS);
  HAL_GPIO_WritePin(channel->cs_port, channel->cs_pin, GPIO_PIN_SET);

  result->hal_status = (uint32_t)status;
  result->frames++;
  result->bytes += frame_length;
  for (uint32_t i = 0U; i < FPGA_SPI_TEST_LAST_FRAME_BYTES; i++)
  {
    g_fpga_spi_test_last_tx[channel->index][i] =
        (i < frame_length) ? tx_frame[i] : 0U;
    g_fpga_spi_test_last_rx[channel->index][i] =
        (i < frame_length) ? rx_frame[i] : 0U;
  }

  if (status == HAL_OK)
  {
    *ack = rx_frame[frame_length - 1U];
  }
  return status;
}

static int transfer_ok(test_channel_t *channel, uint8_t command,
                       const uint8_t *payload, uint16_t length)
{
  uint8_t ack = 0U;
  HAL_StatusTypeDef status = transfer(channel, command, next_sequence(channel),
                                      payload, length, 0U, &ack);
  return (status == HAL_OK) && (ack == ACK_OK);
}

static int transfer_sequence_ok(test_channel_t *channel, uint8_t command,
                                uint8_t sequence, const uint8_t *payload,
                                uint16_t length)
{
  uint8_t ack = 0U;
  HAL_StatusTypeDef status = transfer(channel, command, sequence, payload,
                                      length, 0U, &ack);
  return (status == HAL_OK) && (ack == ACK_OK);
}

static int read_status(test_channel_t *channel, uint32_t *crc_errors)
{
  if (!transfer_ok(channel, CMD_READ_STATUS, NULL, STATUS_SIZE))
  {
    return 0;
  }
  const uint8_t *status = &rx_frame[FRAME_HEADER_SIZE];
  if ((status[0] != 0xC3U) || (status[1] != 0x3CU))
  {
    return 0;
  }
  *crc_errors = load_le32(&status[10]);
  return 1;
}

static int issue_write(test_channel_t *channel, uint32_t address, uint32_t data)
{
  uint8_t payload[12];
  store_le32(&payload[0], address);
  store_le32(&payload[4], data);
  store_le32(&payload[8], 0x0FU);
  channel->pending_command = CMD_AXIL_WRITE;
  channel->pending_sequence = next_sequence(channel);
  channel->pending_address = address;
  return transfer_sequence_ok(channel, channel->pending_command,
                              channel->pending_sequence,
                              payload, sizeof(payload));
}

static int issue_read(test_channel_t *channel, uint32_t address)
{
  uint8_t payload[4];
  store_le32(payload, address);
  channel->pending_command = CMD_AXIL_READ;
  channel->pending_sequence = next_sequence(channel);
  channel->pending_address = address;
  return transfer_sequence_ok(channel, channel->pending_command,
                              channel->pending_sequence,
                              payload, sizeof(payload));
}

static int wait_response(test_channel_t *channel, uint32_t *data)
{
  volatile fpga_spi_test_channel_result_t *result =
      &g_fpga_spi_test_channel[channel->index];

  for (uint32_t retry = 0U; retry < RESPONSE_RETRIES; retry++)
  {
    if (!transfer_ok(channel, CMD_READ_MAILBOX, NULL, AXI_RESPONSE_SIZE))
    {
      return 0;
    }
    const uint8_t *response = &rx_frame[FRAME_HEADER_SIZE];
    if ((response[3] != RESPONSE_MARKER) ||
        (response[2] != channel->pending_sequence) ||
        (response[1] != channel->pending_command))
    {
      result->response_retries++;
      continue;
    }
    if ((response[0] != AXI_OKAY) ||
        (load_le32(&response[4]) != channel->pending_address))
    {
      return 0;
    }
    *data = load_le32(&response[8]);
    return 1;
  }
  return 0;
}

static int axi_write(test_channel_t *channel, uint32_t address, uint32_t data)
{
  uint32_t response_data = 0U;
  return issue_write(channel, address, data) &&
         wait_response(channel, &response_data);
}

static int axi_read(test_channel_t *channel, uint32_t address, uint32_t *data)
{
  return issue_read(channel, address) && wait_response(channel, data);
}

static int run_channel(test_channel_t *channel)
{
  volatile fpga_spi_test_channel_result_t *result =
      &g_fpga_spi_test_channel[channel->index];
  uint32_t start = HAL_GetTick();
  uint32_t value = 0U;
  uint32_t crc_errors = 0U;
  uint32_t scratch = 0xC001CAFEUL ^ channel->salt;

  result->phase = FPGA_SPI_TEST_PHASE_IDLE;
  result->hal_status = HAL_OK;
  result->passed_items = 0U;
  result->failed_item = 0U;
  result->first_mismatch = 0xFFFFFFFFUL;
  result->expected = 0U;
  result->actual = 0U;
  result->frames = 0U;
  result->bytes = 0U;
  result->words_written = 0U;
  result->words_read = 0U;
  result->response_retries = 0U;
  channel->sequence = 0U;
  HAL_GPIO_WritePin(channel->cs_port, channel->cs_pin, GPIO_PIN_SET);

  set_phase(channel, FPGA_SPI_TEST_PHASE_STATUS);
  if (!read_status(channel, &crc_errors))
    return fail(channel, ITEM_STATUS, 0U, 0x3CC3U,
                (uint32_t)rx_frame[6] | ((uint32_t)rx_frame[7] << 8));
  result->baseline_crc_errors = crc_errors;
  result->passed_items |= ITEM_STATUS;

  set_phase(channel, FPGA_SPI_TEST_PHASE_CORE_ID);
  if (!axi_read(channel, CORE_ID_ADDRESS, &value) || (value != CORE_ID_VALUE))
    return fail(channel, ITEM_CORE_ID, CORE_ID_ADDRESS, CORE_ID_VALUE, value);
  result->passed_items |= ITEM_CORE_ID;

  set_phase(channel, FPGA_SPI_TEST_PHASE_SCRATCH);
  if (!axi_write(channel, SCRATCH_ADDRESS, scratch) ||
      !axi_read(channel, SCRATCH_ADDRESS, &value) || (value != scratch))
    return fail(channel, ITEM_SCRATCH, SCRATCH_ADDRESS, scratch, value);
  result->passed_items |= ITEM_SCRATCH;

  set_phase(channel, FPGA_SPI_TEST_PHASE_BRAM_WRITE);
  for (uint32_t i = 0U; i < FPGA_SPI_TEST_WORDS; i++)
  {
    if (!axi_write(channel, channel->bram_base + i * 4U,
                   test_pattern(i, channel->salt)))
      return fail(channel, ITEM_BRAM, i, HAL_OK, result->hal_status);
    result->words_written = i + 1U;
  }

  set_phase(channel, FPGA_SPI_TEST_PHASE_BRAM_READ);
  for (uint32_t i = 0U; i < FPGA_SPI_TEST_WORDS; i++)
  {
    uint32_t expected = test_pattern(i, channel->salt);
    value = 0U;
    if (!axi_read(channel, channel->bram_base + i * 4U, &value) ||
        (value != expected))
      return fail(channel, ITEM_BRAM, i, expected, value);
    result->words_read = i + 1U;
  }
  result->passed_items |= ITEM_BRAM;

  set_phase(channel, FPGA_SPI_TEST_PHASE_BAD_CRC);
  uint8_t ack = 0U;
  if ((transfer(channel, CMD_READ_STATUS, next_sequence(channel), NULL,
                STATUS_SIZE, 1U, &ack) != HAL_OK) || (ack != ACK_ERROR))
    return fail(channel, ITEM_BAD_CRC, 0U, ACK_ERROR, ack);
  result->passed_items |= ITEM_BAD_CRC;

  set_phase(channel, FPGA_SPI_TEST_PHASE_RECOVERY);
  if (!read_status(channel, &crc_errors) ||
      (crc_errors != result->baseline_crc_errors + 1U))
    return fail(channel, ITEM_RECOVERY, 10U,
                result->baseline_crc_errors + 1U, crc_errors);
  result->final_crc_errors = crc_errors;
  result->passed_items |= ITEM_RECOVERY;
  result->elapsed_ms = HAL_GetTick() - start;
  result->phase = FPGA_SPI_TEST_PHASE_PASS;
  return result->passed_items == ITEM_ALL;
}

fpga_spi_test_result_t fpga_spi_test_run(void)
{
  test_channel_t channels[FPGA_SPI_TEST_CHANNELS] = {
      {0U, &hspi2, GPIOC, GPIO_PIN_1, 1UL << 0, 0x01000000UL, 0x22220000UL, 0U, 0U, 0U, 0U},
      {1U, &hspi3, GPIOD, GPIO_PIN_7, 1UL << 1, 0x01008000UL, 0x33330000UL, 0U, 0U, 0U, 0U},
      {2U, &hspi4, GPIOE, GPIO_PIN_11, 1UL << 2, 0x01010000UL, 0x44440000UL, 0U, 0U, 0U, 0U},
      {3U, &hspi5, GPIOH, GPIO_PIN_6, 1UL << 3, 0x01018000UL, 0x55550000UL, 0U, 0U, 0U, 0U}
  };
  uint32_t start = HAL_GetTick();

#if FPGA_SPI_TEST_SLOW_DIAGNOSTIC
  hspi3.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16;
  hspi5.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
  if (HAL_SPI_Init(&hspi3) != HAL_OK)
    g_fpga_spi_test_channel[1].hal_status = HAL_ERROR;
  if (HAL_SPI_Init(&hspi5) != HAL_OK)
    g_fpga_spi_test_channel[3].hal_status = HAL_ERROR;
#endif

  g_fpga_spi_test_result = FPGA_SPI_TEST_RUNNING;
  g_fpga_spi_test_pass_mask = 0U;
  g_fpga_spi_test_fail_mask = 0U;
  g_fpga_spi_test_words = FPGA_SPI_TEST_WORDS;

  for (uint32_t i = 0U; i < FPGA_SPI_TEST_CHANNELS; i++)
  {
    if (run_channel(&channels[i]))
      g_fpga_spi_test_pass_mask |= channels[i].mask;
    else
      g_fpga_spi_test_fail_mask |= channels[i].mask;
  }

  if ((g_fpga_spi_test_fail_mask & (1UL << 3)) != 0U)
  {
    uint8_t payload[12];
    uint8_t ack = 0U;
    store_le32(&payload[0], 0x01018000UL);
    store_le32(&payload[4], 0x5A5AA5A5UL);
    store_le32(&payload[8], 0x0000000FUL);
    g_fpga_spi5_forward_probe_sent =
        (transfer(&channels[3], CMD_AXIL_WRITE, 0xA5U, payload,
                  sizeof(payload), 0U, &ack) == HAL_OK);
    g_fpga_spi5_forward_probe_ack = ack;
  }

  g_fpga_spi_test_elapsed_ms = HAL_GetTick() - start;
  g_fpga_spi_test_result =
      ((g_fpga_spi_test_pass_mask == FPGA_SPI_TEST_ALL_MASK) &&
       (g_fpga_spi_test_fail_mask == 0U))
          ? FPGA_SPI_TEST_PASS
          : FPGA_SPI_TEST_FAIL;
  return (fpga_spi_test_result_t)g_fpga_spi_test_result;
}
