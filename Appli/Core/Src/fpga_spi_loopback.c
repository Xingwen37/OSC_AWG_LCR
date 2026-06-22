/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    fpga_spi_loopback.c
  * @brief   SPI2 FPGA framed PRBS/counter stability test helpers.
  ******************************************************************************
  */
/* USER CODE END Header */

#include "fpga_spi_loopback.h"

#include "gpio.h"
#include "spi.h"
#include <stddef.h>

#define FPGA_SPI_LOOPBACK_MAGIC0                 0xA5U
#define FPGA_SPI_LOOPBACK_MAGIC1                 0x5AU

#define FPGA_SPI_LOOPBACK_CMD_PRBS               0x02U
#define FPGA_SPI_LOOPBACK_CMD_COUNTER            0x03U
#define FPGA_SPI_LOOPBACK_CMD_STATUS             0x04U
#define FPGA_SPI_LOOPBACK_CMD_WALKING1           0x11U
#define FPGA_SPI_LOOPBACK_CMD_WALKING0           0x12U
#define FPGA_SPI_LOOPBACK_CMD_ALTERNATING        0x13U

#define FPGA_SPI_LOOPBACK_SPEED_COUNT            1U
#define FPGA_SPI_LOOPBACK_MODE_COUNT             5U
#define FPGA_SPI_LOOPBACK_LENGTH_COUNT           4U
#define FPGA_SPI_LOOPBACK_QUICK_MS               10000U
#define FPGA_SPI_LOOPBACK_CONFIRM_MS             300000U
#define FPGA_SPI_LOOPBACK_TIMEOUT_MS             1000U
#define FPGA_SPI_LOOPBACK_STATUS_LEN             32U

typedef struct
{
  uint32_t clock_source;
  uint32_t ic_divider;
  uint32_t prescaler;
  uint32_t hz;
} fpga_spi_loopback_speed_t;

static const fpga_spi_loopback_speed_t s_speed_table[FPGA_SPI_LOOPBACK_SPEED_COUNT] =
{
  {RCC_SPI2CLKSOURCE_IC8, 8U, SPI_BAUDRATEPRESCALER_2, 100000000U}
};

static const uint8_t s_mode_table[FPGA_SPI_LOOPBACK_MODE_COUNT] =
{
  FPGA_SPI_LOOPBACK_CMD_PRBS,
  FPGA_SPI_LOOPBACK_CMD_COUNTER,
  FPGA_SPI_LOOPBACK_CMD_WALKING1,
  FPGA_SPI_LOOPBACK_CMD_WALKING0,
  FPGA_SPI_LOOPBACK_CMD_ALTERNATING
};

static const uint16_t s_length_table[FPGA_SPI_LOOPBACK_LENGTH_COUNT] =
{
  64U,
  256U,
  1024U,
  4096U
};

volatile uint32_t g_fpga_spi_loopback_spi_hz = FPGA_SPI_LOOPBACK_SPI_HZ;
volatile uint32_t g_fpga_spi_loopback_speed_index;
volatile uint32_t g_fpga_spi_loopback_stable_max_hz;
volatile uint32_t g_fpga_spi_loopback_first_fail_speed_hz;
volatile uint32_t g_fpga_spi_loopback_round_count;
volatile uint32_t g_fpga_spi_loopback_pass_count;
volatile uint32_t g_fpga_spi_loopback_fail_count;
volatile uint32_t g_fpga_spi_loopback_current_len;
volatile uint32_t g_fpga_spi_loopback_last_result = FPGA_SPI_LOOPBACK_RESULT_IDLE;
volatile uint32_t g_fpga_spi_loopback_last_hal_status = HAL_OK;
volatile uint32_t g_fpga_spi_loopback_first_mismatch_index = 0xFFFFFFFFUL;
volatile uint32_t g_fpga_spi_loopback_expected;
volatile uint32_t g_fpga_spi_loopback_actual;
volatile uint32_t g_fpga_spi_loopback_last_mode;
volatile uint32_t g_fpga_spi_loopback_last_seq;
volatile uint32_t g_fpga_spi_loopback_last_crc_expected;
volatile uint32_t g_fpga_spi_loopback_last_crc_actual;
volatile uint32_t g_fpga_spi_loopback_phase = FPGA_SPI_LOOPBACK_PHASE_QUICK;
volatile uint32_t g_fpga_spi_loopback_confirm_speed_hz;
volatile uint8_t g_fpga_spi_loopback_last_tx[FPGA_SPI_LOOPBACK_MAX_LEN];
volatile uint8_t g_fpga_spi_loopback_last_rx[FPGA_SPI_LOOPBACK_MAX_LEN];

volatile uint32_t g_fpga_spi_loopback_speed_hz[FPGA_SPI_LOOPBACK_SPEED_COUNT];
volatile uint32_t g_fpga_spi_loopback_pass_frames[FPGA_SPI_LOOPBACK_SPEED_COUNT];
volatile uint32_t g_fpga_spi_loopback_fail_frames[FPGA_SPI_LOOPBACK_SPEED_COUNT];
volatile uint32_t g_fpga_spi_loopback_pass_bytes[FPGA_SPI_LOOPBACK_SPEED_COUNT];
volatile uint32_t g_fpga_spi_loopback_fail_bytes[FPGA_SPI_LOOPBACK_SPEED_COUNT];

static uint8_t s_tx_frame[FPGA_SPI_LOOPBACK_MAX_FRAME_LEN];
static uint8_t s_rx_frame[FPGA_SPI_LOOPBACK_MAX_FRAME_LEN];
static uint32_t s_current_speed_index;
static uint32_t s_mode_index;
static uint32_t s_length_index;
static uint32_t s_phase_start_tick;
static uint32_t s_seq;
static uint32_t s_last_fpga_mosi_crc_errors;
static uint32_t s_last_fpga_header_errors;
static uint8_t s_status_baseline_valid;

static void fpga_spi_loopback_cs_high(void)
{
  HAL_GPIO_WritePin(FPGA_SPI_LOOPBACK_CS_GPIO_Port, FPGA_SPI_LOOPBACK_CS_Pin, GPIO_PIN_SET);
}

static void fpga_spi_loopback_cs_low(void)
{
  HAL_GPIO_WritePin(FPGA_SPI_LOOPBACK_CS_GPIO_Port, FPGA_SPI_LOOPBACK_CS_Pin, GPIO_PIN_RESET);
}

static uint8_t prbs_stateless_byte(uint8_t seq, uint16_t seed, uint16_t index)
{
  uint16_t x = (uint16_t)(seed ^ ((uint16_t)seq << 8) ^ seq ^ index ^ (uint16_t)(index << 5) ^ 0xB400U);

  x ^= (uint16_t)(x << 7);
  x ^= (uint16_t)(x >> 9);
  x ^= (uint16_t)(x << 8);

  return (uint8_t)((x >> 8) ^ x);
}

static uint32_t crc32_update(uint32_t crc, uint8_t data)
{
  uint32_t i;

  crc ^= data;
  for (i = 0U; i < 8U; ++i)
  {
    if ((crc & 1U) != 0U)
    {
      crc = (crc >> 1) ^ 0xEDB88320UL;
    }
    else
    {
      crc >>= 1;
    }
  }

  return crc;
}

static uint8_t pattern_byte(uint8_t cmd, uint8_t seq, uint16_t seed, uint16_t index, uint16_t *prbs_state)
{
  (void)prbs_state;

  switch (cmd)
  {
    case FPGA_SPI_LOOPBACK_CMD_PRBS:
      return prbs_stateless_byte(seq, seed, index);

    case FPGA_SPI_LOOPBACK_CMD_COUNTER:
      return (uint8_t)(seq + (uint8_t)index);

    case FPGA_SPI_LOOPBACK_CMD_WALKING1:
      return (uint8_t)(1U << (index & 0x7U));

    case FPGA_SPI_LOOPBACK_CMD_WALKING0:
      return (uint8_t)~(uint8_t)(1U << (index & 0x7U));

    case FPGA_SPI_LOOPBACK_CMD_ALTERNATING:
      return ((index & 1U) != 0U) ? 0xAAU : 0x55U;

    default:
      return (uint8_t)((seed & 0xFFU) ^ seq ^ (uint8_t)index);
  }
}

static uint32_t load_le32(const uint8_t *p)
{
  return ((uint32_t)p[0]) |
         ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

static void store_le32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)v;
  p[1] = (uint8_t)(v >> 8);
  p[2] = (uint8_t)(v >> 16);
  p[3] = (uint8_t)(v >> 24);
}

static void fpga_spi_loopback_snapshot_payload(uint16_t len)
{
  uint16_t i;

  for (i = 0U; i < FPGA_SPI_LOOPBACK_MAX_LEN; ++i)
  {
    if (i < len)
    {
      g_fpga_spi_loopback_last_tx[i] = s_tx_frame[FPGA_SPI_LOOPBACK_FRAME_HDR_LEN + i];
      g_fpga_spi_loopback_last_rx[i] = s_rx_frame[FPGA_SPI_LOOPBACK_FRAME_HDR_LEN + i];
    }
    else
    {
      g_fpga_spi_loopback_last_tx[i] = 0U;
      g_fpga_spi_loopback_last_rx[i] = 0U;
    }
  }
}

static HAL_StatusTypeDef fpga_spi_loopback_set_speed(uint32_t speed_index)
{
  RCC_PeriphCLKInitTypeDef periph_clk = {0};
  HAL_StatusTypeDef status;
  const fpga_spi_loopback_speed_t *speed = &s_speed_table[speed_index];

  fpga_spi_loopback_cs_high();

  periph_clk.PeriphClockSelection = RCC_PERIPHCLK_SPI2;
  periph_clk.Spi2ClockSelection = speed->clock_source;
  if (speed->clock_source == RCC_SPI2CLKSOURCE_IC8)
  {
    periph_clk.ICSelection[RCC_IC8].ClockSelection = RCC_ICCLKSOURCE_PLL2;
    periph_clk.ICSelection[RCC_IC8].ClockDivider = speed->ic_divider;
  }

  status = HAL_RCCEx_PeriphCLKConfig(&periph_clk);
  g_fpga_spi_loopback_last_hal_status = status;
  if (status != HAL_OK)
  {
    return status;
  }

  hspi2.Init.BaudRatePrescaler = speed->prescaler;
  status = HAL_SPI_Init(&hspi2);
  g_fpga_spi_loopback_last_hal_status = status;
  if (status != HAL_OK)
  {
    return status;
  }

  g_fpga_spi_loopback_speed_index = speed_index;
  g_fpga_spi_loopback_spi_hz = speed->hz;
  return HAL_OK;
}

static HAL_StatusTypeDef fpga_spi_loopback_transfer_frame(uint16_t frame_len)
{
  HAL_StatusTypeDef status;

  fpga_spi_loopback_cs_low();
  status = HAL_SPI_TransmitReceive(&hspi2, s_tx_frame, s_rx_frame, frame_len, FPGA_SPI_LOOPBACK_TIMEOUT_MS);
  fpga_spi_loopback_cs_high();

  g_fpga_spi_loopback_last_hal_status = status;
  return status;
}

static void mark_failure(uint32_t speed_index, uint16_t len)
{
  g_fpga_spi_loopback_last_result = FPGA_SPI_LOOPBACK_RESULT_FAIL;
  g_fpga_spi_loopback_fail_count++;
  g_fpga_spi_loopback_fail_frames[speed_index]++;
  g_fpga_spi_loopback_fail_bytes[speed_index] += len;
  if (g_fpga_spi_loopback_first_fail_speed_hz == 0U)
  {
    g_fpga_spi_loopback_first_fail_speed_hz = g_fpga_spi_loopback_speed_hz[speed_index];
  }
}

static fpga_spi_loopback_result_t run_status_read(uint32_t speed_index)
{
  uint16_t i;
  uint16_t frame_len = FPGA_SPI_LOOPBACK_FRAME_HDR_LEN + FPGA_SPI_LOOPBACK_STATUS_LEN + FPGA_SPI_LOOPBACK_FRAME_CRC_LEN;
  uint32_t fpga_mosi_crc_errors;
  uint32_t fpga_header_errors;
  HAL_StatusTypeDef status;

  for (i = 0U; i < frame_len; ++i)
  {
    s_tx_frame[i] = 0U;
    s_rx_frame[i] = 0U;
  }

  s_tx_frame[0] = FPGA_SPI_LOOPBACK_MAGIC0;
  s_tx_frame[1] = FPGA_SPI_LOOPBACK_MAGIC1;
  s_tx_frame[2] = FPGA_SPI_LOOPBACK_CMD_STATUS;
  s_tx_frame[3] = (uint8_t)s_seq;
  s_tx_frame[4] = (uint8_t)FPGA_SPI_LOOPBACK_STATUS_LEN;
  s_tx_frame[5] = 0U;
  s_tx_frame[6] = (uint8_t)(s_seq ^ 0x5AU);
  s_tx_frame[7] = (uint8_t)(s_seq ^ 0xA5U);

  status = fpga_spi_loopback_transfer_frame(frame_len);
  if (status != HAL_OK)
  {
    if (g_fpga_spi_loopback_fail_count == 0U)
    {
      g_fpga_spi_loopback_first_mismatch_index = 0U;
      g_fpga_spi_loopback_expected = HAL_OK;
      g_fpga_spi_loopback_actual = status;
    }
    mark_failure(speed_index, FPGA_SPI_LOOPBACK_STATUS_LEN);
    return FPGA_SPI_LOOPBACK_RESULT_FAIL;
  }

  if ((s_rx_frame[FPGA_SPI_LOOPBACK_FRAME_HDR_LEN] != 0xC3U) ||
      (s_rx_frame[FPGA_SPI_LOOPBACK_FRAME_HDR_LEN + 1U] != 0x3CU))
  {
    if (g_fpga_spi_loopback_fail_count == 0U)
    {
      g_fpga_spi_loopback_first_mismatch_index = FPGA_SPI_LOOPBACK_FRAME_HDR_LEN;
      g_fpga_spi_loopback_expected = 0x3CC3U;
      g_fpga_spi_loopback_actual = ((uint32_t)s_rx_frame[FPGA_SPI_LOOPBACK_FRAME_HDR_LEN]) |
                                    ((uint32_t)s_rx_frame[FPGA_SPI_LOOPBACK_FRAME_HDR_LEN + 1U] << 8);
    }
    mark_failure(speed_index, FPGA_SPI_LOOPBACK_STATUS_LEN);
    return FPGA_SPI_LOOPBACK_RESULT_FAIL;
  }

  fpga_mosi_crc_errors = load_le32(&s_rx_frame[FPGA_SPI_LOOPBACK_FRAME_HDR_LEN + 10U]);
  fpga_header_errors = load_le32(&s_rx_frame[FPGA_SPI_LOOPBACK_FRAME_HDR_LEN + 14U]);
  if (s_status_baseline_valid == 0U)
  {
    s_last_fpga_mosi_crc_errors = fpga_mosi_crc_errors;
    s_last_fpga_header_errors = fpga_header_errors;
    s_status_baseline_valid = 1U;
    return FPGA_SPI_LOOPBACK_RESULT_PASS;
  }

  if ((fpga_mosi_crc_errors != s_last_fpga_mosi_crc_errors) ||
      (fpga_header_errors != s_last_fpga_header_errors))
  {
    if (g_fpga_spi_loopback_fail_count == 0U)
    {
      g_fpga_spi_loopback_first_mismatch_index = FPGA_SPI_LOOPBACK_FRAME_HDR_LEN + 10U;
      g_fpga_spi_loopback_expected = s_last_fpga_mosi_crc_errors;
      g_fpga_spi_loopback_actual = fpga_mosi_crc_errors;
    }
    s_last_fpga_mosi_crc_errors = fpga_mosi_crc_errors;
    s_last_fpga_header_errors = fpga_header_errors;
    mark_failure(speed_index, FPGA_SPI_LOOPBACK_STATUS_LEN);
    return FPGA_SPI_LOOPBACK_RESULT_FAIL;
  }

  return FPGA_SPI_LOOPBACK_RESULT_PASS;
}

static fpga_spi_loopback_result_t run_data_frame(uint32_t speed_index)
{
  uint8_t cmd = s_mode_table[s_mode_index];
  uint16_t len = s_length_table[s_length_index];
  uint16_t seed = (uint16_t)(0xACE1U ^ (s_seq * 73U) ^ (speed_index << 8) ^ len);
  uint16_t frame_len = (uint16_t)(FPGA_SPI_LOOPBACK_FRAME_HDR_LEN + len + FPGA_SPI_LOOPBACK_FRAME_CRC_LEN);
  uint16_t i;
  uint16_t mosi_prbs_state = (uint16_t)(seed ^ (uint16_t)s_seq ^ 0xA5A5U);
  uint16_t miso_prbs_state = (uint16_t)(seed ^ (uint16_t)s_seq ^ 0x5A5AU);
  uint32_t tx_crc = 0xFFFFFFFFUL;
  uint32_t expected_rx_crc = 0xFFFFFFFFUL;
  uint32_t actual_rx_crc = 0xFFFFFFFFUL;
  HAL_StatusTypeDef status;

  for (i = 0U; i < frame_len; ++i)
  {
    s_tx_frame[i] = 0U;
    s_rx_frame[i] = 0U;
  }

  s_tx_frame[0] = FPGA_SPI_LOOPBACK_MAGIC0;
  s_tx_frame[1] = FPGA_SPI_LOOPBACK_MAGIC1;
  s_tx_frame[2] = cmd;
  s_tx_frame[3] = (uint8_t)s_seq;
  s_tx_frame[4] = (uint8_t)len;
  s_tx_frame[5] = (uint8_t)(len >> 8);
  s_tx_frame[6] = (uint8_t)seed;
  s_tx_frame[7] = (uint8_t)(seed >> 8);

  for (i = 0U; i < len; ++i)
  {
    uint8_t tx_byte = pattern_byte(cmd, (uint8_t)s_seq, seed, i, &mosi_prbs_state);
    s_tx_frame[FPGA_SPI_LOOPBACK_FRAME_HDR_LEN + i] = tx_byte;
    tx_crc = crc32_update(tx_crc, tx_byte);
  }

  tx_crc = ~tx_crc;
  store_le32(&s_tx_frame[FPGA_SPI_LOOPBACK_FRAME_HDR_LEN + len], tx_crc);

  g_fpga_spi_loopback_current_len = len;
  if (g_fpga_spi_loopback_fail_count == 0U)
  {
    g_fpga_spi_loopback_last_mode = cmd;
    g_fpga_spi_loopback_last_seq = s_seq;
    g_fpga_spi_loopback_last_crc_expected = 0U;
    g_fpga_spi_loopback_last_crc_actual = 0U;
    g_fpga_spi_loopback_first_mismatch_index = 0xFFFFFFFFUL;
    g_fpga_spi_loopback_expected = 0U;
    g_fpga_spi_loopback_actual = 0U;
  }

  status = fpga_spi_loopback_transfer_frame(frame_len);
  fpga_spi_loopback_snapshot_payload(len);
  if (status != HAL_OK)
  {
    if (g_fpga_spi_loopback_fail_count == 0U)
    {
      g_fpga_spi_loopback_first_mismatch_index = 0U;
      g_fpga_spi_loopback_expected = HAL_OK;
      g_fpga_spi_loopback_actual = status;
    }
    mark_failure(speed_index, len);
    return FPGA_SPI_LOOPBACK_RESULT_FAIL;
  }

  /* MISO payload byte 0 is treated as a pipeline dummy byte.  Still generate
   * and CRC it so stateful patterns such as PRBS advance exactly like FPGA. */
  for (i = 0U; i < len; ++i)
  {
    uint8_t expected = pattern_byte(cmd, (uint8_t)s_seq, seed, i, &miso_prbs_state);
    uint8_t actual = s_rx_frame[FPGA_SPI_LOOPBACK_FRAME_HDR_LEN + i];
    if (i == 0U)
    {
      continue;
    }
    expected_rx_crc = crc32_update(expected_rx_crc, expected);
    actual_rx_crc = crc32_update(actual_rx_crc, actual);
    if (actual != expected)
    {
      if (g_fpga_spi_loopback_fail_count == 0U)
      {
        g_fpga_spi_loopback_first_mismatch_index = i;
        g_fpga_spi_loopback_expected = expected;
        g_fpga_spi_loopback_actual = actual;
        g_fpga_spi_loopback_last_crc_expected = ~expected_rx_crc;
        g_fpga_spi_loopback_last_crc_actual = ~actual_rx_crc;
      }
      mark_failure(speed_index, len);
      return FPGA_SPI_LOOPBACK_RESULT_FAIL;
    }
  }

  expected_rx_crc = ~expected_rx_crc;
  actual_rx_crc = ~actual_rx_crc;
  g_fpga_spi_loopback_last_crc_expected = expected_rx_crc;
  g_fpga_spi_loopback_last_crc_actual = actual_rx_crc;
  if (actual_rx_crc != expected_rx_crc)
  {
    if (g_fpga_spi_loopback_fail_count == 0U)
    {
      g_fpga_spi_loopback_first_mismatch_index = 0xFFFFFFFEUL;
      g_fpga_spi_loopback_expected = expected_rx_crc;
      g_fpga_spi_loopback_actual = actual_rx_crc;
    }
    mark_failure(speed_index, len);
    return FPGA_SPI_LOOPBACK_RESULT_FAIL;
  }

  if (run_status_read(speed_index) != FPGA_SPI_LOOPBACK_RESULT_PASS)
  {
    return FPGA_SPI_LOOPBACK_RESULT_FAIL;
  }

  g_fpga_spi_loopback_last_result = FPGA_SPI_LOOPBACK_RESULT_PASS;
  g_fpga_spi_loopback_pass_count++;
  g_fpga_spi_loopback_pass_frames[speed_index]++;
  g_fpga_spi_loopback_pass_bytes[speed_index] += len;
  if ((g_fpga_spi_loopback_fail_frames[speed_index] == 0U) &&
      (g_fpga_spi_loopback_speed_hz[speed_index] > g_fpga_spi_loopback_stable_max_hz))
  {
    g_fpga_spi_loopback_stable_max_hz = g_fpga_spi_loopback_speed_hz[speed_index];
  }

  return FPGA_SPI_LOOPBACK_RESULT_PASS;
}

static void advance_pattern(void)
{
  s_seq++;
  s_mode_index++;
  if (s_mode_index >= FPGA_SPI_LOOPBACK_MODE_COUNT)
  {
    s_mode_index = 0U;
    s_length_index++;
    if (s_length_index >= FPGA_SPI_LOOPBACK_LENGTH_COUNT)
    {
      s_length_index = 0U;
    }
  }
}

static uint32_t highest_clean_speed_index(void)
{
  int32_t i;

  for (i = (int32_t)FPGA_SPI_LOOPBACK_SPEED_COUNT - 1; i >= 0; --i)
  {
    if ((g_fpga_spi_loopback_pass_frames[i] > 0U) &&
        (g_fpga_spi_loopback_fail_frames[i] == 0U))
    {
      return (uint32_t)i;
    }
  }

  return 0U;
}

void fpga_spi_loopback_init(void)
{
  uint32_t i;

  fpga_spi_loopback_cs_high();

  g_fpga_spi_loopback_spi_hz = FPGA_SPI_LOOPBACK_SPI_HZ;
  g_fpga_spi_loopback_speed_index = 0U;
  g_fpga_spi_loopback_stable_max_hz = 0U;
  g_fpga_spi_loopback_first_fail_speed_hz = 0U;
  g_fpga_spi_loopback_round_count = 0U;
  g_fpga_spi_loopback_pass_count = 0U;
  g_fpga_spi_loopback_fail_count = 0U;
  g_fpga_spi_loopback_current_len = 0U;
  g_fpga_spi_loopback_last_result = FPGA_SPI_LOOPBACK_RESULT_IDLE;
  g_fpga_spi_loopback_last_hal_status = HAL_OK;
  g_fpga_spi_loopback_first_mismatch_index = 0xFFFFFFFFUL;
  g_fpga_spi_loopback_expected = 0U;
  g_fpga_spi_loopback_actual = 0U;
  g_fpga_spi_loopback_last_mode = 0U;
  g_fpga_spi_loopback_last_seq = 0U;
  g_fpga_spi_loopback_last_crc_expected = 0U;
  g_fpga_spi_loopback_last_crc_actual = 0U;
  g_fpga_spi_loopback_phase = FPGA_SPI_LOOPBACK_PHASE_QUICK;
  g_fpga_spi_loopback_confirm_speed_hz = 0U;

  for (i = 0U; i < FPGA_SPI_LOOPBACK_SPEED_COUNT; ++i)
  {
    g_fpga_spi_loopback_speed_hz[i] = s_speed_table[i].hz;
    g_fpga_spi_loopback_pass_frames[i] = 0U;
    g_fpga_spi_loopback_fail_frames[i] = 0U;
    g_fpga_spi_loopback_pass_bytes[i] = 0U;
    g_fpga_spi_loopback_fail_bytes[i] = 0U;
  }

  for (i = 0U; i < FPGA_SPI_LOOPBACK_MAX_LEN; ++i)
  {
    g_fpga_spi_loopback_last_tx[i] = 0U;
    g_fpga_spi_loopback_last_rx[i] = 0U;
  }

  s_current_speed_index = 0U;
  s_mode_index = 0U;
  s_length_index = 0U;
  s_phase_start_tick = HAL_GetTick();
  s_seq = 0U;
  s_last_fpga_mosi_crc_errors = 0U;
  s_last_fpga_header_errors = 0U;
  s_status_baseline_valid = 0U;
}

HAL_StatusTypeDef fpga_spi_loopback_transfer(const uint8_t *tx, uint8_t *rx, uint16_t len)
{
  HAL_StatusTypeDef status;

  if ((tx == NULL) || (rx == NULL) || (len == 0U) || (len > FPGA_SPI_LOOPBACK_MAX_LEN))
  {
    g_fpga_spi_loopback_last_hal_status = HAL_ERROR;
    return HAL_ERROR;
  }

  g_fpga_spi_loopback_current_len = len;

  fpga_spi_loopback_cs_low();
  status = HAL_SPI_TransmitReceive(&hspi2, (uint8_t *)tx, rx, len, FPGA_SPI_LOOPBACK_TIMEOUT_MS);
  fpga_spi_loopback_cs_high();

  g_fpga_spi_loopback_last_hal_status = status;
  return status;
}

fpga_spi_loopback_result_t fpga_spi_loopback_selftest(void)
{
  fpga_spi_loopback_result_t result;
  uint32_t now = HAL_GetTick();

  if (g_fpga_spi_loopback_phase == FPGA_SPI_LOOPBACK_PHASE_DONE)
  {
    return (g_fpga_spi_loopback_fail_count == 0U) ?
           FPGA_SPI_LOOPBACK_RESULT_PASS :
           FPGA_SPI_LOOPBACK_RESULT_FAIL;
  }

  if (fpga_spi_loopback_set_speed(s_current_speed_index) != HAL_OK)
  {
    if (g_fpga_spi_loopback_fail_count == 0U)
    {
      g_fpga_spi_loopback_first_mismatch_index = 0U;
      g_fpga_spi_loopback_expected = HAL_OK;
      g_fpga_spi_loopback_actual = g_fpga_spi_loopback_last_hal_status;
    }
    mark_failure(s_current_speed_index, 0U);
    return FPGA_SPI_LOOPBACK_RESULT_FAIL;
  }

  g_fpga_spi_loopback_round_count++;
  result = run_data_frame(s_current_speed_index);
  advance_pattern();

  now = HAL_GetTick();
  if (g_fpga_spi_loopback_phase == FPGA_SPI_LOOPBACK_PHASE_QUICK)
  {
    if ((now - s_phase_start_tick) >= FPGA_SPI_LOOPBACK_QUICK_MS)
    {
      s_current_speed_index++;
      s_phase_start_tick = now;
      if (s_current_speed_index >= FPGA_SPI_LOOPBACK_SPEED_COUNT)
      {
        s_current_speed_index = highest_clean_speed_index();
        g_fpga_spi_loopback_phase = FPGA_SPI_LOOPBACK_PHASE_CONFIRM;
        g_fpga_spi_loopback_confirm_speed_hz = g_fpga_spi_loopback_speed_hz[s_current_speed_index];
      }
    }
  }
  else if ((now - s_phase_start_tick) >= FPGA_SPI_LOOPBACK_CONFIRM_MS)
  {
    g_fpga_spi_loopback_phase = FPGA_SPI_LOOPBACK_PHASE_DONE;
  }

  return result;
}
