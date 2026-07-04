/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    ad9288_test.c
  * @brief   AD9288 scope/capture validation over ac7100b_ad_da_regs.
  ******************************************************************************
  */
/* USER CODE END Header */

#include "ad9288_test.h"

#include "ac7100b_ad_da_regs.h"

#define AD9288_SCOPE_SAMPLE_HZ       AC7100B_AD_DA_SAMPLE_CLOCK_100M
#define AD9288_SCOPE_DEPTH           256UL
#define AD9288_SCOPE_PRETRIGGER      16UL
#define AD9288_SCOPE_TIMEOUT_MS      1000UL
#define AD9288_SCOPE_POLL_DELAY_MS   1UL

volatile uint32_t g_ad9288_scope_test_phase;
volatile uint32_t g_ad9288_scope_test_error;
volatile uint32_t g_ad9288_scope_test_last_value;
volatile uint32_t g_ad9288_scope_test_last_hal_status;
volatile uint32_t g_ad9288_scope_test_case_count;
volatile uint32_t g_ad9288_scope_test_pass_count;
volatile uint32_t g_ad9288_scope_test_id;
volatile uint32_t g_ad9288_scope_test_version;
volatile uint32_t g_ad9288_scope_test_status;
volatile uint32_t g_ad9288_scope_test_sample_hz;
volatile uint32_t g_ad9288_scope_test_frontend;
volatile uint32_t g_ad9288_scope_test_scope_status;
volatile uint32_t g_ad9288_scope_test_scope_count;
volatile uint32_t g_ad9288_scope_test_data_a0;
volatile uint32_t g_ad9288_scope_test_data_b0;
volatile uint32_t g_ad9288_scope_test_data_a_mid;
volatile uint32_t g_ad9288_scope_test_data_b_mid;
volatile uint32_t g_ad9288_scope_test_data_a_last;
volatile uint32_t g_ad9288_scope_test_data_b_last;
volatile uint32_t g_ad9288_scope_test_stats_a;
volatile uint32_t g_ad9288_scope_test_stats_b;
volatile uint32_t g_ad9288_scope_test_adc_a_minmax;
volatile uint32_t g_ad9288_scope_test_adc_b_minmax;
volatile uint32_t g_ad9288_scope_test_adc_a_clip;
volatile uint32_t g_ad9288_scope_test_adc_b_clip;

static fpga_axil_channel_t s_ad9288_ch;

static HAL_StatusTypeDef read32(uint32_t offset, uint32_t *data)
{
  return fpga_axil_read32(&s_ad9288_ch, AC7100B_AD_DA_ADDR(offset), data);
}

static HAL_StatusTypeDef write32(uint32_t offset, uint32_t data)
{
  return fpga_axil_write32(&s_ad9288_ch, AC7100B_AD_DA_ADDR(offset), data, 0x0FU);
}

static int expect_ok(HAL_StatusTypeDef status, uint32_t error_code)
{
  if (status == HAL_OK)
  {
    return 1;
  }
  g_ad9288_scope_test_error = error_code;
  return 0;
}

static int expect_value(uint32_t got, uint32_t expected, uint32_t error_code)
{
  g_ad9288_scope_test_last_value = got;
  if (got == expected)
  {
    return 1;
  }
  g_ad9288_scope_test_error = error_code;
  return 0;
}

static int expect_mask(uint32_t got, uint32_t mask, uint32_t expected, uint32_t error_code)
{
  g_ad9288_scope_test_last_value = got;
  if ((got & mask) == expected)
  {
    return 1;
  }
  g_ad9288_scope_test_error = error_code;
  return 0;
}

static void init_state(void)
{
  g_ad9288_scope_test_phase = 0x0001UL;
  g_ad9288_scope_test_error = 0UL;
  g_ad9288_scope_test_last_value = 0UL;
  g_ad9288_scope_test_last_hal_status = HAL_OK;
  g_ad9288_scope_test_case_count = 0UL;
  g_ad9288_scope_test_pass_count = 0UL;
  g_ad9288_scope_test_id = 0UL;
  g_ad9288_scope_test_version = 0UL;
  g_ad9288_scope_test_status = 0UL;
  g_ad9288_scope_test_sample_hz = 0UL;
  g_ad9288_scope_test_frontend = 0UL;
  g_ad9288_scope_test_scope_status = 0UL;
  g_ad9288_scope_test_scope_count = 0UL;
  g_ad9288_scope_test_data_a0 = 0UL;
  g_ad9288_scope_test_data_b0 = 0UL;
  g_ad9288_scope_test_data_a_mid = 0UL;
  g_ad9288_scope_test_data_b_mid = 0UL;
  g_ad9288_scope_test_data_a_last = 0UL;
  g_ad9288_scope_test_data_b_last = 0UL;
  g_ad9288_scope_test_stats_a = 0UL;
  g_ad9288_scope_test_stats_b = 0UL;
  g_ad9288_scope_test_adc_a_minmax = 0UL;
  g_ad9288_scope_test_adc_b_minmax = 0UL;
  g_ad9288_scope_test_adc_a_clip = 0UL;
  g_ad9288_scope_test_adc_b_clip = 0UL;
}

static int init_bus(fpga_axil_bus_id_t bus_id)
{
  g_ad9288_scope_test_phase = 0x010000UL;
  if (!expect_ok(fpga_axil_channel_init_bus(&s_ad9288_ch, bus_id,
                                            &g_ad9288_scope_test_last_hal_status),
                 0x010001UL))
  {
    return 0;
  }
  return 1;
}

static int verify_identity(void)
{
  uint32_t data;

  g_ad9288_scope_test_phase = 0x020000UL;
  if (!expect_ok(read32(AC7100B_AD_DA_REG_ID, &data), 0x020001UL) ||
      !expect_value(data, AC7100B_AD_DA_ID_VALUE, 0x020002UL))
  {
    return 0;
  }
  g_ad9288_scope_test_id = data;

  if (!expect_ok(read32(AC7100B_AD_DA_REG_VERSION, &data), 0x020003UL) ||
      !expect_value(data, AC7100B_AD_DA_VERSION_VALUE, 0x020004UL))
  {
    return 0;
  }
  g_ad9288_scope_test_version = data;

  if (!expect_ok(read32(AC7100B_AD_DA_REG_STATUS, &data), 0x020005UL) ||
      !expect_mask(data, AC7100B_STATUS_MMCM_LOCKED, AC7100B_STATUS_MMCM_LOCKED,
                   0x020006UL))
  {
    return 0;
  }
  g_ad9288_scope_test_status = data;

  if (!expect_ok(read32(AC7100B_AD_DA_REG_SAMPLE_CLOCK_HZ, &data), 0x020007UL) ||
      !expect_value(data, AD9288_SCOPE_SAMPLE_HZ, 0x020008UL))
  {
    return 0;
  }
  g_ad9288_scope_test_sample_hz = data;
  return 1;
}

static int verify_frontend_and_stats(void)
{
  uint32_t data;

  g_ad9288_scope_test_phase = 0x030000UL;
  if (!expect_ok(write32(AC7100B_AD_DA_REG_ADC_FRONTEND,
                         AC7100B_ADC_FRONTEND_AC_X1), 0x030001UL) ||
      !expect_ok(read32(AC7100B_AD_DA_REG_ADC_FRONTEND, &data), 0x030002UL) ||
      !expect_value(data, AC7100B_ADC_FRONTEND_AC_X1, 0x030003UL))
  {
    return 0;
  }

  if (!expect_ok(write32(AC7100B_AD_DA_REG_ADC_FRONTEND,
                         AC7100B_ADC_FRONTEND_AC_X10), 0x030004UL) ||
      !expect_ok(read32(AC7100B_AD_DA_REG_ADC_FRONTEND, &data), 0x030005UL) ||
      !expect_value(data, AC7100B_ADC_FRONTEND_AC_X10, 0x030006UL))
  {
    return 0;
  }
  g_ad9288_scope_test_frontend = data;

  if (!expect_ok(read32(AC7100B_AD_DA_REG_ADC_A_MINMAX,
                        (uint32_t *)&g_ad9288_scope_test_adc_a_minmax), 0x030101UL) ||
      !expect_ok(read32(AC7100B_AD_DA_REG_ADC_B_MINMAX,
                        (uint32_t *)&g_ad9288_scope_test_adc_b_minmax), 0x030102UL) ||
      !expect_ok(read32(AC7100B_AD_DA_REG_ADC_A_CLIP_COUNTS,
                        (uint32_t *)&g_ad9288_scope_test_adc_a_clip), 0x030103UL) ||
      !expect_ok(read32(AC7100B_AD_DA_REG_ADC_B_CLIP_COUNTS,
                        (uint32_t *)&g_ad9288_scope_test_adc_b_clip), 0x030104UL))
  {
    return 0;
  }
  return 1;
}

static int read_scope_word(uint32_t index, volatile uint32_t *data_a, volatile uint32_t *data_b)
{
  uint32_t a;
  uint32_t b;

  if (!expect_ok(write32(AC7100B_AD_DA_REG_SCOPE_READ_ADDRESS, index), 0x050001UL) ||
      !expect_ok(read32(AC7100B_AD_DA_REG_SCOPE_READ_DATA_A, &a), 0x050002UL) ||
      !expect_ok(read32(AC7100B_AD_DA_REG_SCOPE_READ_DATA_B, &b), 0x050003UL))
  {
    return 0;
  }
  *data_a = a;
  *data_b = b;
  return 1;
}

static int verify_scope_capture(void)
{
  uint32_t data;
  uint32_t start_tick;

  g_ad9288_scope_test_phase = 0x040000UL;
  if (!expect_ok(write32(AC7100B_AD_DA_REG_MODE, AC7100B_MODE_AWG), 0x040001UL) ||
      !expect_ok(write32(AC7100B_AD_DA_REG_CONTROL, AC7100B_CONTROL_ENABLE), 0x040002UL) ||
      !expect_ok(write32(AC7100B_AD_DA_REG_SCOPE_CONTROL, AC7100B_SCOPE_CONTROL_CLEAR), 0x040003UL) ||
      !expect_ok(write32(AC7100B_AD_DA_REG_SCOPE_A_DECIMATION, 1UL), 0x040004UL) ||
      !expect_ok(write32(AC7100B_AD_DA_REG_SCOPE_B_DECIMATION, 1UL), 0x040005UL) ||
      !expect_ok(write32(AC7100B_AD_DA_REG_SCOPE_TRIGGER_CFG,
                         AC7100B_SCOPE_TRIGGER_SOURCE_IMMEDIATE |
                         AC7100B_SCOPE_TRIGGER_EDGE_RISING |
                         AC7100B_SCOPE_TRIGGER_A_MODE_RAW |
                         AC7100B_SCOPE_TRIGGER_B_MODE_RAW), 0x040006UL) ||
      !expect_ok(write32(AC7100B_AD_DA_REG_SCOPE_A_TRIGGER_LEVEL, 0UL), 0x040007UL) ||
      !expect_ok(write32(AC7100B_AD_DA_REG_SCOPE_B_TRIGGER_LEVEL, 0UL), 0x040008UL) ||
      !expect_ok(write32(AC7100B_AD_DA_REG_SCOPE_PRETRIGGER,
                         AD9288_SCOPE_PRETRIGGER), 0x040009UL) ||
      !expect_ok(write32(AC7100B_AD_DA_REG_SCOPE_CAPTURE_DEPTH,
                         AD9288_SCOPE_DEPTH), 0x04000AUL))
  {
    return 0;
  }

  if (!expect_ok(write32(AC7100B_AD_DA_REG_SCOPE_CONTROL,
                         AC7100B_SCOPE_CONTROL_SINGLE |
                         AC7100B_SCOPE_CONTROL_FORCE_TRIGGER), 0x040101UL))
  {
    return 0;
  }

  start_tick = HAL_GetTick();
  do
  {
    if (!expect_ok(read32(AC7100B_AD_DA_REG_SCOPE_STATUS, &data), 0x040201UL))
    {
      return 0;
    }
    g_ad9288_scope_test_scope_status = data;
    if ((data & AC7100B_SCOPE_STATUS_DONE) != 0UL)
    {
      break;
    }
    HAL_Delay(AD9288_SCOPE_POLL_DELAY_MS);
  } while ((HAL_GetTick() - start_tick) < AD9288_SCOPE_TIMEOUT_MS);

  if (!expect_mask(data, AC7100B_SCOPE_STATUS_DONE, AC7100B_SCOPE_STATUS_DONE,
                   0x040202UL) ||
      !expect_mask(data, AC7100B_SCOPE_STATUS_OVERFLOW, 0UL, 0x040203UL))
  {
    return 0;
  }
  g_ad9288_scope_test_scope_count = AC7100B_SCOPE_STATUS_WRITE_COUNT(data);
  if (!expect_value(g_ad9288_scope_test_scope_count, AD9288_SCOPE_DEPTH, 0x040204UL))
  {
    return 0;
  }

  if (!read_scope_word(0UL, &g_ad9288_scope_test_data_a0,
                       &g_ad9288_scope_test_data_b0) ||
      !read_scope_word(AD9288_SCOPE_DEPTH / 2UL, &g_ad9288_scope_test_data_a_mid,
                       &g_ad9288_scope_test_data_b_mid) ||
      !read_scope_word(AD9288_SCOPE_DEPTH - 1UL, &g_ad9288_scope_test_data_a_last,
                       &g_ad9288_scope_test_data_b_last) ||
      !expect_ok(read32(AC7100B_AD_DA_REG_SCOPE_STATS_A,
                        (uint32_t *)&g_ad9288_scope_test_stats_a), 0x050101UL) ||
      !expect_ok(read32(AC7100B_AD_DA_REG_SCOPE_STATS_B,
                        (uint32_t *)&g_ad9288_scope_test_stats_b), 0x050102UL))
  {
    return 0;
  }
  return 1;
}

void ad9288_scope_startup_test_bus(fpga_axil_bus_id_t bus_id)
{
  init_state();

  if (!init_bus(bus_id))
  {
    return;
  }

  g_ad9288_scope_test_case_count++;
  if (!verify_identity())
  {
    return;
  }
  g_ad9288_scope_test_pass_count++;

  g_ad9288_scope_test_case_count++;
  if (!verify_frontend_and_stats())
  {
    return;
  }
  g_ad9288_scope_test_pass_count++;

  g_ad9288_scope_test_case_count++;
  if (!verify_scope_capture())
  {
    return;
  }
  g_ad9288_scope_test_pass_count++;

  g_ad9288_scope_test_phase = 0xFFFF0001UL;
}

void ad9288_scope_startup_test(void)
{
  ad9288_scope_startup_test_bus(FPGA_AXIL_BUS_SPI4);
}
