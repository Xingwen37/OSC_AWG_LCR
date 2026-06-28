/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    ad9708_test.c
  * @brief   Optional AD9708 full-startup digital coverage test.
  ******************************************************************************
  */
/* USER CODE END Header */

#include "ad9708_test.h"

#include "ad9708.h"
#include <string.h>

#define AD_DA_ID_ADDR               0x00200000UL
#define AD_DA_VERSION_ADDR          0x00200004UL
#define AD9708_CH1_CFG0_ADDR        0x00200044UL
#define AD9708_CH1_CFG1_ADDR        0x00200048UL
#define AD9708_CH1_STEP_ADDR        0x0020004CUL
#define AD9708_CH2_CFG0_ADDR        0x00200050UL
#define AD9708_CH2_CFG1_ADDR        0x00200054UL
#define AD9708_CH2_STEP_ADDR        0x00200058UL
#define AD_DA_EXPECTED_ID           0x41444441UL
#define AD_DA_EXPECTED_VERSION      0x00030000UL
#define AD9708_TEST_DAC_CLK_HZ      50000000UL

volatile uint32_t g_ad9708_test_phase;
volatile uint32_t g_ad9708_test_error;
volatile uint32_t g_ad9708_test_last_value;
volatile uint32_t g_ad9708_test_last_hal_status;
volatile uint32_t g_ad9708_test_case_count;
volatile uint32_t g_ad9708_test_pass_count;

static uint8_t prbs8_next(uint8_t x)
{
  uint8_t feedback = (uint8_t)(((x >> 7) ^ (x >> 5) ^ (x >> 4) ^ (x >> 3)) & 1U);
  return (uint8_t)((x << 1) | feedback);
}

static int expect_ok(HAL_StatusTypeDef status, uint32_t error_code)
{
  if (status == HAL_OK)
  {
    return 1;
  }
  g_ad9708_test_error = error_code;
  return 0;
}

static int expect_value(uint32_t got, uint32_t expected, uint32_t error_code)
{
  g_ad9708_test_last_value = got;
  if (got == expected)
  {
    return 1;
  }
  g_ad9708_test_error = error_code;
  return 0;
}

static int expect_error(HAL_StatusTypeDef status, uint32_t error_code)
{
  if (status == HAL_ERROR)
  {
    return 1;
  }
  g_ad9708_test_error = error_code;
  return 0;
}

static int verify_id_version(ad9708_bus_t *bus, uint32_t phase_base)
{
  uint32_t data;

  g_ad9708_test_phase = phase_base + 1UL;
  if (!expect_ok(ad9708_read32(bus, AD_DA_ID_ADDR, &data), phase_base + 0x101UL) ||
      !expect_value(data, AD_DA_EXPECTED_ID, phase_base + 0x102UL))
  {
    return 0;
  }

  g_ad9708_test_phase = phase_base + 2UL;
  if (!expect_ok(ad9708_read32(bus, AD_DA_VERSION_ADDR, &data), phase_base + 0x201UL) ||
      !expect_value(data, AD_DA_EXPECTED_VERSION, phase_base + 0x202UL))
  {
    return 0;
  }
  return 1;
}

static int verify_table_pattern(ad9708_bus_t *writer,
                                ad9708_bus_t *reader,
                                ad9708_channel_id_t channel,
                                uint16_t points,
                                uint8_t seed,
                                uint32_t phase_base)
{
  uint8_t value = seed;
  uint8_t readback;
  uint8_t read_buffer;
  uint32_t status;

  if (!expect_ok(ad9708_get_status(writer, &status), phase_base + 0x0F000UL))
  {
    return 0;
  }
  read_buffer = (uint8_t)((((status >> ((channel == AD9708_CH1) ? 2U : 3U)) & 1UL) ^ 1UL));

  for (uint16_t i = 0U; i < points; ++i)
  {
    value = prbs8_next(value);
    g_ad9708_test_phase = phase_base + i;
    if (!expect_ok(ad9708_table_write(writer, channel, i, value),
                   phase_base + 0x10000UL + i))
    {
      return 0;
    }
  }

  value = seed;
  for (uint16_t i = 0U; i < points; ++i)
  {
    value = prbs8_next(value);
    if (!expect_ok(ad9708_table_read(reader, channel, read_buffer, i, &readback),
                   phase_base + 0x20000UL + i) ||
        !expect_value(readback, value, phase_base + 0x30000UL + i))
    {
      return 0;
    }
  }
  return 1;
}

static int verify_config_readback(ad9708_bus_t *bus,
                                  ad9708_channel_id_t channel,
                                  const ad9708_channel_config_t *config,
                                  uint32_t error_base)
{
  uint32_t cfg0_addr = (channel == AD9708_CH1) ? AD9708_CH1_CFG0_ADDR :
                                                   AD9708_CH2_CFG0_ADDR;
  uint32_t cfg1_addr = (channel == AD9708_CH1) ? AD9708_CH1_CFG1_ADDR :
                                                   AD9708_CH2_CFG1_ADDR;
  uint32_t step_addr = (channel == AD9708_CH1) ? AD9708_CH1_STEP_ADDR :
                                                   AD9708_CH2_STEP_ADDR;
  uint32_t expected_cfg0 = ((uint32_t)config->waveform & 0x7UL) |
                           ((uint32_t)config->point_count << 3) |
                           ((uint32_t)config->amplitude << 16) |
                           ((uint32_t)config->offset << 24);
  uint32_t expected_cfg1 = (uint32_t)config->duty |
                           ((uint32_t)config->phase_offset << 8);
  uint32_t data;

  if (!expect_ok(ad9708_read32(bus, cfg0_addr, &data), error_base + 1UL) ||
      !expect_value(data, expected_cfg0, error_base + 2UL) ||
      !expect_ok(ad9708_read32(bus, cfg1_addr, &data), error_base + 3UL) ||
      !expect_value(data, expected_cfg1, error_base + 4UL) ||
      !expect_ok(ad9708_read32(bus, step_addr, &data), error_base + 5UL) ||
      !expect_value(data, config->step_q16, error_base + 6UL))
  {
    return 0;
  }
  return 1;
}

static int verify_internal_shape(ad9708_bus_t *bus,
                                 ad9708_channel_id_t channel,
                                 ad9708_waveform_t waveform,
                                 uint16_t points,
                                 uint32_t error_base)
{
  uint16_t indexes[5] = {0U, (uint16_t)(points / 4U),
                         (uint16_t)(points / 2U), (uint16_t)((3U * points) / 4U),
                         (uint16_t)(points - 1U)};
  uint8_t samples[5];
  uint8_t buffer;
  uint32_t status;

  if (!expect_ok(ad9708_get_status(bus, &status), error_base + 1UL))
  {
    return 0;
  }
  buffer = (uint8_t)((((status >> ((channel == AD9708_CH1) ? 2U : 3U)) & 1UL) ^ 1UL));
  for (uint32_t i = 0U; i < 5U; ++i)
  {
    if (!expect_ok(ad9708_table_read(bus, channel, buffer, indexes[i], &samples[i]),
                   error_base + 0x10UL + i))
    {
      return 0;
    }
  }

  if (waveform == AD9708_WAVE_SINE)
  {
    if (!((samples[1] > 200U) && (samples[3] < 80U)))
    {
      return expect_value(((uint32_t)samples[1] << 8) | samples[3], 0xFFFFFFFFUL,
                          error_base + 0x20UL);
    }
  }
  else if (waveform == AD9708_WAVE_SQUARE)
  {
    if (!((samples[0] > 200U) && (samples[2] < 20U)))
    {
      return expect_value(((uint32_t)samples[0] << 8) | samples[2], 0xFFFFFFFFUL,
                          error_base + 0x21UL);
    }
  }
  else if (waveform == AD9708_WAVE_SAW)
  {
    if (!((samples[0] < 20U) && (samples[4] > 230U)))
    {
      return expect_value(((uint32_t)samples[0] << 8) | samples[4], 0xFFFFFFFFUL,
                          error_base + 0x22UL);
    }
  }
  else if (!((samples[0] > 200U) && (samples[2] < 20U)))
  {
    return expect_value(((uint32_t)samples[0] << 8) | samples[2], 0xFFFFFFFFUL,
                        error_base + 0x23UL);
  }
  return 1;
}

static ad9708_bus_t *bus_for_channel(ad9708_bus_t *spi4,
                                     ad9708_bus_t *spi5,
                                     ad9708_channel_id_t channel)
{
  return (channel == AD9708_CH1) ? spi4 : spi5;
}

static int verify_internal_matrix(ad9708_bus_t *spi4, ad9708_bus_t *spi5)
{
  static const ad9708_point_count_t point_counts[] = {
    AD9708_POINTS_16, AD9708_POINTS_64, AD9708_POINTS_256,
    AD9708_POINTS_1024, AD9708_POINTS_4096
  };
  ad9708_channel_config_t config;

  memset(&config, 0, sizeof(config));
  config.amplitude = 255U;
  config.offset = 128U;
  config.duty = 64U;
  config.phase_offset = 0U;

  for (uint32_t channel = 0U; channel < 2U; ++channel)
  {
    for (uint32_t waveform = 0U; waveform < 4U; ++waveform)
    {
      for (uint32_t p = 0U; p < (sizeof(point_counts) / sizeof(point_counts[0])); ++p)
      {
        uint32_t phase = 0x100000UL | (channel << 16) | (waveform << 12) | (p << 8);
        config.waveform = (ad9708_waveform_t)waveform;
        config.point_count = point_counts[p];
        config.step_q16 = ad9708_step_from_frequency(AD9708_TEST_DAC_CLK_HZ,
                                                     100000UL, config.point_count);
        g_ad9708_test_phase = phase;
        g_ad9708_test_case_count++;
        ad9708_channel_id_t channel_id = (ad9708_channel_id_t)channel;
        ad9708_bus_t *bus = bus_for_channel(spi4, spi5, channel_id);
        if (!expect_ok(ad9708_configure_channel(bus, channel_id, &config),
                       phase + 1UL) ||
            !verify_config_readback(bus, channel_id, &config, phase + 0x20UL) ||
            !expect_ok(ad9708_generate(bus, channel_id), phase + 2UL) ||
            !expect_ok(ad9708_wait_not_busy(bus, 500U), phase + 3UL) ||
            !verify_internal_shape(bus, channel_id,
                                   (ad9708_waveform_t)waveform, config.point_count,
                                   phase + 0x40UL))
        {
          return 0;
        }
        g_ad9708_test_pass_count++;
      }
    }
  }
  return 1;
}

static int configure_external_lengths(ad9708_bus_t *spi4, ad9708_bus_t *spi5)
{
  ad9708_channel_config_t config;

  memset(&config, 0, sizeof(config));
  config.waveform = AD9708_WAVE_SINE;
  config.amplitude = 255U;
  config.offset = 128U;
  config.duty = 128U;
  config.step_q16 = 0x00010000UL;
  config.point_count = AD9708_POINTS_16;
  if (!expect_ok(ad9708_configure_channel(spi4, AD9708_CH1, &config), 0x050001UL))
  {
    return 0;
  }
  config.point_count = AD9708_POINTS_64;
  return expect_ok(ad9708_configure_channel(spi5, AD9708_CH2, &config), 0x050002UL);
}

static int verify_driver_validation(ad9708_bus_t *bus)
{
  static const uint16_t invalid_points[] = {0U, 15U, 17U, 255U, 512U, 4095U, 4097U, 8191U};
  ad9708_channel_config_t config;

  memset(&config, 0, sizeof(config));
  config.waveform = AD9708_WAVE_SINE;
  config.point_count = AD9708_POINTS_1024;
  config.amplitude = 255U;
  config.offset = 128U;
  config.duty = 128U;
  config.step_q16 = 0x00010000UL;

  for (uint32_t i = 0U; i < (sizeof(invalid_points) / sizeof(invalid_points[0])); ++i)
  {
    config.point_count = (ad9708_point_count_t)invalid_points[i];
    if (!expect_error(ad9708_configure_channel(bus, AD9708_CH1, &config),
                      0x060000UL + i))
    {
      return 0;
    }
  }
  config.point_count = AD9708_POINTS_1024;
  config.step_q16 = 0UL;
  if (!expect_error(ad9708_configure_channel(bus, AD9708_CH1, &config), 0x060100UL))
  {
    return 0;
  }
  config.step_q16 = ((uint32_t)config.point_count << 16);
  if (!expect_error(ad9708_configure_channel(bus, AD9708_CH1, &config), 0x060101UL) ||
      !expect_value(ad9708_step_from_frequency(AD9708_TEST_DAC_CLK_HZ, 100000UL,
                                               (ad9708_point_count_t)512U),
                    0UL, 0x060102UL))
  {
    return 0;
  }
  return 1;
}

static int verify_rtl_invalid_points(ad9708_bus_t *bus)
{
  static const uint16_t invalid_points[] = {0U, 15U, 17U, 255U, 512U, 4095U, 4097U, 8191U};
  ad9708_channel_config_t valid;
  uint32_t valid_cfg0;
  uint32_t invalid_cfg0;
  uint32_t status;

  memset(&valid, 0, sizeof(valid));
  valid.waveform = AD9708_WAVE_SINE;
  valid.point_count = AD9708_POINTS_16;
  valid.amplitude = 255U;
  valid.offset = 128U;
  valid.duty = 128U;
  valid.step_q16 = 0x00010000UL;
  if (!expect_ok(ad9708_configure_channel(bus, AD9708_CH1, &valid), 0x070001UL) ||
      !expect_ok(ad9708_read32(bus, AD9708_CH1_CFG0_ADDR, &valid_cfg0), 0x070002UL))
  {
    return 0;
  }

  for (uint32_t i = 0U; i < (sizeof(invalid_points) / sizeof(invalid_points[0])); ++i)
  {
    invalid_cfg0 = (valid_cfg0 & ~0x0000FFF8UL) | ((uint32_t)invalid_points[i] << 3);
    if (!expect_ok(ad9708_write32(bus, AD9708_CH1_CFG0_ADDR, invalid_cfg0),
                   0x071000UL + i) ||
        !expect_ok(ad9708_get_status(bus, &status), 0x072000UL + i) ||
        ((status & (1UL << 6)) == 0UL))
    {
      g_ad9708_test_error = 0x073000UL + i;
      return 0;
    }
    if (!expect_ok(ad9708_configure_channel(bus, AD9708_CH1, &valid),
                   0x074000UL + i) ||
        !expect_ok(ad9708_clear_error(bus), 0x075000UL + i) ||
        !expect_ok(ad9708_get_status(bus, &status), 0x076000UL + i) ||
        ((status & (1UL << 6)) != 0UL))
    {
      g_ad9708_test_error = 0x077000UL + i;
      return 0;
    }
  }
  return 1;
}

static int configure_generate_pair(ad9708_bus_t *spi4, ad9708_bus_t *spi5)
{
  ad9708_channel_config_t ch1;
  ad9708_channel_config_t ch2;

  memset(&ch1, 0, sizeof(ch1));
  memset(&ch2, 0, sizeof(ch2));
  ch1.waveform = AD9708_WAVE_SINE;
  ch1.point_count = AD9708_POINTS_1024;
  ch1.amplitude = 255U;
  ch1.offset = 128U;
  ch1.duty = 128U;
  ch1.phase_offset = 0U;
  ch1.step_q16 = ad9708_step_from_frequency(AD9708_TEST_DAC_CLK_HZ, 100000UL,
                                            ch1.point_count);
  ch2 = ch1;
  ch2.waveform = AD9708_WAVE_SQUARE;
  ch2.phase_offset = 1024U;

  g_ad9708_test_phase = 0x0401UL;
  if (!expect_ok(ad9708_configure_channel(spi4, AD9708_CH1, &ch1), 0x040101UL) ||
      !expect_ok(ad9708_configure_channel(spi5, AD9708_CH2, &ch2), 0x040102UL) ||
      !expect_ok(ad9708_generate(spi4, AD9708_CH1), 0x040103UL) ||
      !expect_ok(ad9708_wait_not_busy(spi4, 500U), 0x040104UL) ||
      !expect_ok(ad9708_generate(spi5, AD9708_CH2), 0x040105UL) ||
      !expect_ok(ad9708_wait_not_busy(spi5, 500U), 0x040106UL) ||
      !expect_ok(ad9708_commit(spi4, AD9708_CH1), 0x040107UL) ||
      !expect_ok(ad9708_commit(spi5, AD9708_CH2), 0x040108UL) ||
      !expect_ok(ad9708_start(spi4), 0x040109UL))
  {
    return 0;
  }
  return 1;
}

static ad9708_point_count_t point_count_for_index(uint32_t index)
{
  static const ad9708_point_count_t points[] = {
    AD9708_POINTS_16,
    AD9708_POINTS_64,
    AD9708_POINTS_256,
    AD9708_POINTS_1024,
    AD9708_POINTS_4096,
  };
  return points[index % (sizeof(points) / sizeof(points[0]))];
}

static int configure_scope_case(ad9708_bus_t *spi4,
                                ad9708_bus_t *spi5,
                                ad9708_waveform_t waveform,
                                ad9708_point_count_t points,
                                uint32_t output_hz)
{
  ad9708_channel_config_t config;

  memset(&config, 0, sizeof(config));
  config.waveform = waveform;
  config.point_count = points;
  config.amplitude = 255U;
  config.offset = 128U;
  config.duty = 128U;
  config.phase_offset = 0U;
  config.step_q16 = ad9708_step_from_frequency(AD9708_TEST_DAC_CLK_HZ,
                                               output_hz,
                                               points);

  if (config.step_q16 == 0UL)
  {
    return 0;
  }
  for (uint32_t attempt = 0UL; attempt < 10UL; ++attempt)
  {
    if (ad9708_stop(spi4) != HAL_OK)
    {
      HAL_Delay(50U);
      continue;
    }
    HAL_Delay(10U);
    if (ad9708_configure_channel(spi4, AD9708_CH1, &config) != HAL_OK)
    {
      HAL_Delay(50U);
      continue;
    }
    HAL_Delay(10U);
    if (ad9708_configure_channel(spi5, AD9708_CH2, &config) != HAL_OK)
    {
      HAL_Delay(50U);
      continue;
    }
    HAL_Delay(10U);
    if ((ad9708_generate(spi4, AD9708_CH1) != HAL_OK) ||
        (ad9708_wait_not_busy(spi4, 5000U) != HAL_OK))
    {
      HAL_Delay(50U);
      continue;
    }
    HAL_Delay(10U);
    if ((ad9708_generate(spi5, AD9708_CH2) != HAL_OK) ||
        (ad9708_wait_not_busy(spi5, 5000U) != HAL_OK))
    {
      HAL_Delay(50U);
      continue;
    }
    HAL_Delay(10U);
    if (ad9708_commit(spi4, AD9708_CH1) != HAL_OK)
    {
      HAL_Delay(50U);
      continue;
    }
    HAL_Delay(10U);
    if (ad9708_commit(spi5, AD9708_CH2) != HAL_OK)
    {
      HAL_Delay(50U);
      continue;
    }
    HAL_Delay(10U);
    if (ad9708_start(spi4) == HAL_OK)
    {
      return 1;
    }
    HAL_Delay(20U);
  }
  return 0;
}

void ad9708_scope_sweep_test(void)
{
  ad9708_bus_t spi4;
  ad9708_bus_t spi5;
  const uint32_t dwell_ms = 2200UL;
  const uint32_t output_hz = 100000UL;

  g_ad9708_test_phase = 0xA0000000UL;
  g_ad9708_test_error = 0UL;
  g_ad9708_test_last_value = 0UL;
  g_ad9708_test_last_hal_status = HAL_OK;
  g_ad9708_test_case_count = 0UL;
  g_ad9708_test_pass_count = 0UL;

  if (!expect_ok(ad9708_bus_init(&spi5, AD9708_BUS_SPI5,
                                 &g_ad9708_test_last_hal_status), 0xA0000102UL))
  {
    return;
  }
  if (!expect_ok(ad9708_bus_init(&spi4, AD9708_BUS_SPI4,
                                 &g_ad9708_test_last_hal_status), 0xA0000101UL))
  {
    return;
  }
  if (!verify_id_version(&spi5, 0xA0000300UL))
  {
    return;
  }
  if (!verify_id_version(&spi4, 0xA0000200UL))
  {
    return;
  }

  while (1)
  {
    for (uint32_t waveform = 0UL; waveform <= (uint32_t)AD9708_WAVE_PULSE; ++waveform)
    {
      for (uint32_t point_index = 0UL; point_index < 5UL; ++point_index)
      {
        ad9708_point_count_t points = point_count_for_index(point_index);
        uint32_t phase = 0xA1000000UL |
                         ((waveform & 0xFUL) << 16) |
                         ((point_index & 0xFUL) << 8);
        g_ad9708_test_phase = phase;
        g_ad9708_test_case_count++;
        if (!configure_scope_case(&spi4, &spi5, (ad9708_waveform_t)waveform,
                                  points, output_hz))
        {
          g_ad9708_test_error = phase | 0xEEUL;
          return;
        }
        g_ad9708_test_pass_count++;
        HAL_Delay(dwell_ms);
      }
    }
  }
}

void ad9708_full_startup_test(void)
{
  ad9708_bus_t spi4;
  ad9708_bus_t spi5;

  g_ad9708_test_phase = 0x0001UL;
  g_ad9708_test_error = 0UL;
  g_ad9708_test_last_value = 0UL;
  g_ad9708_test_last_hal_status = HAL_OK;
  g_ad9708_test_case_count = 0UL;
  g_ad9708_test_pass_count = 0UL;

  if (!expect_ok(ad9708_bus_init(&spi5, AD9708_BUS_SPI5,
                                 &g_ad9708_test_last_hal_status), 0x000102UL))
  {
    return;
  }
  if (!expect_ok(ad9708_bus_init(&spi4, AD9708_BUS_SPI4,
                                 &g_ad9708_test_last_hal_status), 0x000101UL))
  {
    return;
  }

  if (!verify_id_version(&spi5, 0x0200UL) ||
      !verify_id_version(&spi4, 0x0100UL) ||
      !verify_driver_validation(&spi4) ||
      !configure_external_lengths(&spi4, &spi5) ||
      !verify_table_pattern(&spi4, &spi4, AD9708_CH1, 16U, 0x5AU, 0x030000UL) ||
      !verify_table_pattern(&spi5, &spi5, AD9708_CH2, 64U, 0xC3U, 0x031000UL) ||
      !verify_rtl_invalid_points(&spi4) ||
      !configure_generate_pair(&spi4, &spi5) ||
      !verify_internal_matrix(&spi4, &spi5) ||
      !configure_generate_pair(&spi4, &spi5))
  {
    return;
  }

  g_ad9708_test_phase = 0xFFFF0001UL;
}
