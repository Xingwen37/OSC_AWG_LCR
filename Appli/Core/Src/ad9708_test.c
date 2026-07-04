/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    ad9708_test.c
  * @brief   AD/DA IQ register adaptation startup tests.
  ******************************************************************************
  */
/* USER CODE END Header */

#include "ad9708_test.h"

#include "ac7100b_ad_da_regs.h"
#include "ad9708.h"
#include <string.h>

#define AD9708_TEST_SAMPLE_HZ       AC7100B_AD_DA_SAMPLE_CLOCK_100M
#define AD9708_TEST_DAC1_HZ         10000UL
#define AD9708_TEST_DAC2_HZ         100000UL
#define AD9708_TEST_TIMEOUT_MS      500U
#define AD9708_TEST_DAC1_FTW_LO     0xBAC710CBUL
#define AD9708_TEST_DAC1_FTW_HI     0x00068DB8UL
#define AD9708_TEST_DAC2_FTW_LO     0x4BC6A7F0UL
#define AD9708_TEST_DAC2_FTW_HI     0x00418937UL

volatile uint32_t g_ad9708_test_phase;
volatile uint32_t g_ad9708_test_error;
volatile uint32_t g_ad9708_test_last_value;
volatile uint32_t g_ad9708_test_last_hal_status;
volatile uint32_t g_ad9708_test_case_count;
volatile uint32_t g_ad9708_test_pass_count;
volatile uint32_t g_ad9708_test_id;
volatile uint32_t g_ad9708_test_version;
volatile uint32_t g_ad9708_test_status;
volatile uint32_t g_ad9708_test_sample_hz;
volatile uint32_t g_ad9708_test_dac1_cfg;
volatile uint32_t g_ad9708_test_dac2_cfg;
volatile uint32_t g_ad9708_test_dac1_ftw_lo;
volatile uint32_t g_ad9708_test_dac1_ftw_hi;
volatile uint32_t g_ad9708_test_dac2_ftw_lo;
volatile uint32_t g_ad9708_test_dac2_ftw_hi;
volatile uint32_t g_ad9708_test_scope_status;
volatile uint32_t g_ad9708_test_iq_status;
volatile uint32_t g_ad9708_test_sample_count;
volatile uint32_t g_ad9708_test_cycle_count;
volatile uint32_t g_ad9708_test_iq_i_a_lo;
volatile uint32_t g_ad9708_test_iq_q_a_lo;
volatile uint32_t g_ad9708_test_iq_i_b_lo;
volatile uint32_t g_ad9708_test_iq_q_b_lo;
volatile uint32_t g_ad9708_test_mag_a;
volatile uint32_t g_ad9708_test_phase_a;
volatile uint32_t g_ad9708_test_mag_b;
volatile uint32_t g_ad9708_test_phase_b;
volatile uint32_t g_ad9708_test_capture_status;
volatile uint32_t g_ad9708_test_capture_data;
volatile uint32_t g_ad9708_test_spi5_probe_id;
volatile uint32_t g_ad9708_test_spi5_probe_error;
volatile uint32_t g_ad9708_test_spi5_probe_hal_status;
volatile uint32_t g_ad9708_test_probe_id[4];
volatile uint32_t g_ad9708_test_probe_error[4];
volatile uint32_t g_ad9708_test_probe_hal_status[4];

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

static int expect_mask(uint32_t got, uint32_t mask, uint32_t expected, uint32_t error_code)
{
  g_ad9708_test_last_value = got;
  if ((got & mask) == expected)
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
  if (!expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_ID), &data),
                 phase_base + 0x101UL) ||
      !expect_value(data, AC7100B_AD_DA_ID_VALUE, phase_base + 0x102UL))
  {
    return 0;
  }
  g_ad9708_test_id = data;

  g_ad9708_test_phase = phase_base + 2UL;
  if (!expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_VERSION),
                               &data), phase_base + 0x201UL) ||
      !expect_value(data, AC7100B_AD_DA_VERSION_VALUE, phase_base + 0x202UL))
  {
    return 0;
  }
  g_ad9708_test_version = data;
  return 1;
}

static int verify_static_status(ad9708_bus_t *bus, uint32_t phase_base)
{
  uint32_t data;

  g_ad9708_test_phase = phase_base + 1UL;
  if (!expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_STATUS),
                               &data), phase_base + 0x101UL) ||
      !expect_mask(data, AC7100B_STATUS_MMCM_LOCKED, AC7100B_STATUS_MMCM_LOCKED,
                   phase_base + 0x102UL))
  {
    return 0;
  }
  g_ad9708_test_status = data;

  g_ad9708_test_phase = phase_base + 2UL;
  if (!expect_ok(ad9708_read32(bus,
                               AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_SAMPLE_CLOCK_HZ),
                               &data), phase_base + 0x201UL) ||
      !expect_value(data, AD9708_TEST_SAMPLE_HZ, phase_base + 0x202UL))
  {
    return 0;
  }
  g_ad9708_test_sample_hz = data;
  return 1;
}

static int verify_driver_validation(ad9708_bus_t *bus)
{
  ad9708_channel_config_t config;

  memset(&config, 0, sizeof(config));
  config.waveform = AD9708_WAVE_SINE;
  config.point_count = AD9708_POINTS_1024;
  config.amplitude = 255U;
  config.offset = 128U;
  config.duty = 128U;
  config.phase_offset = 0U;
  config.step_q16 = AD9708_TEST_DAC1_HZ;

  if (!expect_value(ad9708_step_from_frequency(AD9708_TEST_SAMPLE_HZ,
                                               AD9708_TEST_DAC1_HZ,
                                               AD9708_POINTS_1024),
                    AD9708_TEST_DAC1_HZ, 0x060001UL))
  {
    return 0;
  }

  config.waveform = (ad9708_waveform_t)4U;
  if (ad9708_configure_channel(bus, AD9708_CH1, &config) != HAL_ERROR)
  {
    g_ad9708_test_error = 0x060101UL;
    return 0;
  }

  config.waveform = AD9708_WAVE_SINE;
  config.step_q16 = 0UL;
  if (ad9708_configure_channel(bus, AD9708_CH1, &config) != HAL_ERROR)
  {
    g_ad9708_test_error = 0x060102UL;
    return 0;
  }

  config.step_q16 = (AD9708_TEST_SAMPLE_HZ / 2UL) + 1UL;
  if (ad9708_configure_channel(bus, AD9708_CH1, &config) != HAL_ERROR)
  {
    g_ad9708_test_error = 0x060103UL;
    return 0;
  }

  if (!expect_value(ad9708_step_from_frequency(AD9708_TEST_SAMPLE_HZ,
                                               AD9708_TEST_DAC1_HZ,
                                               (ad9708_point_count_t)512U),
                    0UL, 0x060104UL))
  {
    return 0;
  }
  return 1;
}

static void probe_bus_entry(ad9708_bus_id_t bus_id, uint32_t index)
{
  ad9708_bus_t bus;
  uint32_t data = 0xFFFFFFFFUL;

  if (index >= 4UL)
  {
    return;
  }

  g_ad9708_test_probe_id[index] = data;
  g_ad9708_test_probe_error[index] = 0UL;
  g_ad9708_test_probe_hal_status[index] = HAL_OK;

  if (ad9708_bus_init(&bus, bus_id,
                      &g_ad9708_test_probe_hal_status[index]) != HAL_OK)
  {
    g_ad9708_test_probe_error[index] = 0x0F0101UL + index;
    return;
  }
  if (ad9708_read32(&bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_ID), &data) != HAL_OK)
  {
    g_ad9708_test_probe_error[index] = 0x0F0201UL + index;
    g_ad9708_test_probe_id[index] = data;
    return;
  }
  g_ad9708_test_probe_id[index] = data;
  if (data != AC7100B_AD_DA_ID_VALUE)
  {
    g_ad9708_test_probe_error[index] = 0x0F0202UL + index;
  }
}

static void probe_all_entries(void)
{
  probe_bus_entry(AD9708_BUS_SPI2, 0UL);
  probe_bus_entry(AD9708_BUS_SPI3, 1UL);
  probe_bus_entry(AD9708_BUS_SPI4, 2UL);
  probe_bus_entry(AD9708_BUS_SPI5, 3UL);
  g_ad9708_test_spi5_probe_id = g_ad9708_test_probe_id[3];
  g_ad9708_test_spi5_probe_error = g_ad9708_test_probe_error[3];
  g_ad9708_test_spi5_probe_hal_status = g_ad9708_test_probe_hal_status[3];
}

static int configure_and_verify_awg(ad9708_bus_t *bus)
{
  ad9708_channel_config_t ch1;
  ad9708_channel_config_t ch2;
  uint32_t data;

  memset(&ch1, 0, sizeof(ch1));
  ch1.waveform = AD9708_WAVE_SINE;
  ch1.point_count = AD9708_POINTS_1024;
  ch1.amplitude = 255U;
  ch1.offset = 128U;
  ch1.duty = 128U;
  ch1.phase_offset = 0U;
  ch1.step_q16 = AD9708_TEST_DAC1_HZ;
  ch2 = ch1;
  ch2.step_q16 = AD9708_TEST_DAC2_HZ;

  g_ad9708_test_phase = 0x040100UL;
  if (!expect_ok(ad9708_stop(bus), 0x040101UL) ||
      !expect_ok(ad9708_configure_channel(bus, AD9708_CH1, &ch1), 0x040102UL) ||
      !expect_ok(ad9708_configure_channel(bus, AD9708_CH2, &ch2), 0x040103UL) ||
      !expect_ok(ad9708_generate(bus, AD9708_CH1), 0x040104UL) ||
      !expect_ok(ad9708_generate(bus, AD9708_CH2), 0x040105UL))
  {
    return 0;
  }

  if (!expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC1_CFG),
                               &data), 0x040201UL) ||
      !expect_value(data, AC7100B_DAC_CFG_VALUE(1U, 255U, 128U), 0x040202UL))
  {
    return 0;
  }
  g_ad9708_test_dac1_cfg = data;

  if (!expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC2_CFG),
                               &data), 0x040203UL) ||
      !expect_value(data, AC7100B_DAC_CFG_VALUE(1U, 255U, 128U), 0x040204UL))
  {
    return 0;
  }
  g_ad9708_test_dac2_cfg = data;

  if (!expect_ok(ad9708_read32(bus,
                               AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC1_FREQ_WORD_LO),
                               &data), 0x040301UL) ||
      !expect_value(data, AD9708_TEST_DAC1_FTW_LO, 0x040302UL))
  {
    return 0;
  }
  g_ad9708_test_dac1_ftw_lo = data;

  if (!expect_ok(ad9708_read32(bus,
                               AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC1_FREQ_WORD_HI),
                               &data), 0x040303UL) ||
      !expect_value(data, AD9708_TEST_DAC1_FTW_HI, 0x040304UL))
  {
    return 0;
  }
  g_ad9708_test_dac1_ftw_hi = data;

  if (!expect_ok(ad9708_read32(bus,
                               AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC2_FREQ_WORD_LO),
                               &data), 0x040305UL) ||
      !expect_value(data, AD9708_TEST_DAC2_FTW_LO, 0x040306UL))
  {
    return 0;
  }
  g_ad9708_test_dac2_ftw_lo = data;

  if (!expect_ok(ad9708_read32(bus,
                               AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC2_FREQ_WORD_HI),
                               &data), 0x040307UL) ||
      !expect_value(data, AD9708_TEST_DAC2_FTW_HI, 0x040308UL))
  {
    return 0;
  }
  g_ad9708_test_dac2_ftw_hi = data;

  if (!expect_ok(ad9708_start(bus), 0x040401UL) ||
      !expect_ok(ad9708_wait_not_busy(bus, AD9708_TEST_TIMEOUT_MS), 0x040402UL) ||
      !expect_ok(ad9708_get_status(bus, &data), 0x040403UL) ||
      !expect_mask(data, AC7100B_STATUS_MMCM_LOCKED, AC7100B_STATUS_MMCM_LOCKED,
                   0x040404UL))
  {
    return 0;
  }
  g_ad9708_test_status = data;
  return 1;
}

static int verify_scope_and_iq_registers(ad9708_bus_t *bus)
{
  uint32_t data;

  g_ad9708_test_phase = 0x080100UL;
  if (!expect_ok(ad9708_write32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_ADC_FRONTEND),
                                AC7100B_ADC_FRONTEND_AC_X1), 0x080101UL) ||
      !expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_ADC_FRONTEND),
                               &data), 0x080102UL) ||
      !expect_value(data, AC7100B_ADC_FRONTEND_AC_X1, 0x080103UL))
  {
    return 0;
  }

  if (!expect_ok(ad9708_write32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_ADC_FRONTEND),
                                AC7100B_ADC_FRONTEND_AC_X10), 0x080104UL) ||
      !expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_ADC_FRONTEND),
                               &data), 0x080105UL) ||
      !expect_value(data, AC7100B_ADC_FRONTEND_AC_X10, 0x080106UL))
  {
    return 0;
  }

  if (!expect_ok(ad9708_write32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_IQ_WINDOW_SAMPLES),
                                100000UL), 0x080201UL) ||
      !expect_ok(ad9708_write32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_IQ_WINDOW_MODE),
                                0x00000005UL), 0x080202UL) ||
      !expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_IQ_WINDOW_MODE),
                               &data), 0x080203UL) ||
      !expect_value(data, 0x00000005UL, 0x080204UL))
  {
    return 0;
  }
  g_ad9708_test_iq_status = data;

  if (!expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_SAMPLE_COUNT),
                               &data), 0x080205UL))
  {
    return 0;
  }
  g_ad9708_test_sample_count = data;
  if (!expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_CYCLE_COUNT),
                               &data), 0x080206UL))
  {
    return 0;
  }
  g_ad9708_test_cycle_count = data;
  if (!expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_IQ_I_A_LO),
                               &data), 0x080207UL))
  {
    return 0;
  }
  g_ad9708_test_iq_i_a_lo = data;
  if (!expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_IQ_Q_A_LO),
                               &data), 0x080208UL))
  {
    return 0;
  }
  g_ad9708_test_iq_q_a_lo = data;
  if (!expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_IQ_I_B_LO),
                               &data), 0x080209UL))
  {
    return 0;
  }
  g_ad9708_test_iq_i_b_lo = data;
  if (!expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_IQ_Q_B_LO),
                               &data), 0x08020AUL))
  {
    return 0;
  }
  g_ad9708_test_iq_q_b_lo = data;
  if (!expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_MAG_A),
                               &data), 0x08020BUL))
  {
    return 0;
  }
  g_ad9708_test_mag_a = data;
  if (!expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_PHASE_A),
                               &data), 0x08020CUL))
  {
    return 0;
  }
  g_ad9708_test_phase_a = data;
  if (!expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_MAG_B),
                               &data), 0x08020DUL))
  {
    return 0;
  }
  g_ad9708_test_mag_b = data;
  if (!expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_PHASE_B),
                               &data), 0x08020EUL))
  {
    return 0;
  }
  g_ad9708_test_phase_b = data;

  if (!expect_ok(ad9708_write32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_CAPTURE_ADDRESS),
                                0UL), 0x080281UL) ||
      !expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_CAPTURE_STATUS),
                               &data), 0x080282UL))
  {
    return 0;
  }
  g_ad9708_test_capture_status = data;
  if (!expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_CAPTURE_DATA),
                               &data), 0x080283UL))
  {
    return 0;
  }
  g_ad9708_test_capture_data = data;

  if (!expect_ok(ad9708_write32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_SCOPE_CONTROL),
                                AC7100B_SCOPE_CONTROL_CLEAR), 0x080301UL) ||
      !expect_ok(ad9708_write32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_SCOPE_A_DECIMATION),
                                16UL), 0x080302UL) ||
      !expect_ok(ad9708_write32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_SCOPE_B_DECIMATION),
                                16UL), 0x080303UL) ||
      !expect_ok(ad9708_write32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_SCOPE_PRETRIGGER),
                                512UL), 0x080304UL) ||
      !expect_ok(ad9708_write32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_SCOPE_CAPTURE_DEPTH),
                                1024UL), 0x080305UL) ||
      !expect_ok(ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_SCOPE_STATUS),
                               &data), 0x080306UL))
  {
    return 0;
  }
  g_ad9708_test_scope_status = data;
  return 1;
}

static void init_test_state(void)
{
  g_ad9708_test_phase = 0x0001UL;
  g_ad9708_test_error = 0UL;
  g_ad9708_test_last_value = 0UL;
  g_ad9708_test_last_hal_status = HAL_OK;
  g_ad9708_test_case_count = 0UL;
  g_ad9708_test_pass_count = 0UL;
  g_ad9708_test_id = 0UL;
  g_ad9708_test_version = 0UL;
  g_ad9708_test_status = 0UL;
  g_ad9708_test_sample_hz = 0UL;
  g_ad9708_test_dac1_cfg = 0UL;
  g_ad9708_test_dac2_cfg = 0UL;
  g_ad9708_test_dac1_ftw_lo = 0UL;
  g_ad9708_test_dac1_ftw_hi = 0UL;
  g_ad9708_test_dac2_ftw_lo = 0UL;
  g_ad9708_test_dac2_ftw_hi = 0UL;
  g_ad9708_test_scope_status = 0UL;
  g_ad9708_test_iq_status = 0UL;
  g_ad9708_test_sample_count = 0UL;
  g_ad9708_test_cycle_count = 0UL;
  g_ad9708_test_iq_i_a_lo = 0UL;
  g_ad9708_test_iq_q_a_lo = 0UL;
  g_ad9708_test_iq_i_b_lo = 0UL;
  g_ad9708_test_iq_q_b_lo = 0UL;
  g_ad9708_test_mag_a = 0UL;
  g_ad9708_test_phase_a = 0UL;
  g_ad9708_test_mag_b = 0UL;
  g_ad9708_test_phase_b = 0UL;
  g_ad9708_test_capture_status = 0UL;
  g_ad9708_test_capture_data = 0UL;
  g_ad9708_test_spi5_probe_id = 0UL;
  g_ad9708_test_spi5_probe_error = 0UL;
  g_ad9708_test_spi5_probe_hal_status = 0UL;
  for (uint32_t i = 0UL; i < 4UL; ++i)
  {
    g_ad9708_test_probe_id[i] = 0UL;
    g_ad9708_test_probe_error[i] = 0UL;
    g_ad9708_test_probe_hal_status[i] = 0UL;
  }
}

void ad9708_scope_sweep_test_bus(ad9708_bus_id_t bus_id)
{
  ad9708_bus_t bus;

  init_test_state();
  g_ad9708_test_phase = 0xA0000000UL;

  if (!expect_ok(ad9708_bus_init(&bus, bus_id,
                                 &g_ad9708_test_last_hal_status), 0xA0000101UL) ||
      !verify_id_version(&bus, 0xA0000200UL) ||
      !verify_static_status(&bus, 0xA0000300UL) ||
      !configure_and_verify_awg(&bus))
  {
    return;
  }
  probe_all_entries();
  g_ad9708_test_case_count = 1UL;
  g_ad9708_test_pass_count = 1UL;

  while (1)
  {
    HAL_Delay(1000U);
  }
}

void ad9708_scope_sweep_test(void)
{
  ad9708_scope_sweep_test_bus(AD9708_BUS_SPI4);
}

void ad9708_full_startup_test_bus(ad9708_bus_id_t bus_id)
{
  ad9708_bus_t bus;

  init_test_state();

  if (!expect_ok(ad9708_bus_init(&bus, bus_id,
                                 &g_ad9708_test_last_hal_status), 0x000101UL))
  {
    return;
  }
  probe_all_entries();

  g_ad9708_test_case_count++;
  if (!verify_id_version(&bus, 0x0100UL) ||
      !verify_static_status(&bus, 0x0300UL))
  {
    return;
  }
  g_ad9708_test_pass_count++;

  g_ad9708_test_case_count++;
  if (!verify_driver_validation(&bus))
  {
    return;
  }
  g_ad9708_test_pass_count++;

  g_ad9708_test_case_count++;
  if (!configure_and_verify_awg(&bus))
  {
    return;
  }
  g_ad9708_test_pass_count++;

  g_ad9708_test_case_count++;
  if (!verify_scope_and_iq_registers(&bus))
  {
    return;
  }
  g_ad9708_test_pass_count++;

  g_ad9708_test_phase = 0xFFFF0001UL;
}

void ad9708_full_startup_test(void)
{
  ad9708_full_startup_test_bus(AD9708_BUS_SPI4);
}
