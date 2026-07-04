/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    ad9708.c
  * @brief   AD9708 AWG control over the FPGA ac7100b_ad_da_regs map.
  ******************************************************************************
  */
/* USER CODE END Header */

#include "ad9708.h"

#include "ac7100b_ad_da_regs.h"
#include "spi.h"

#define AD9708_DEFAULT_SAMPLE_HZ        AC7100B_AD_DA_SAMPLE_CLOCK_100M
#define AD9708_MAX_OUTPUT_HZ            (AD9708_DEFAULT_SAMPLE_HZ / 2U)
#define AD9708_PHASE_FULL_SCALE         4096UL

static HAL_StatusTypeDef validate_channel(ad9708_channel_id_t channel)
{
  return (channel <= AD9708_CH2) ? HAL_OK : HAL_ERROR;
}

static HAL_StatusTypeDef validate_points(ad9708_point_count_t points)
{
  switch (points)
  {
    case AD9708_POINTS_16:
    case AD9708_POINTS_64:
    case AD9708_POINTS_256:
    case AD9708_POINTS_1024:
    case AD9708_POINTS_4096:
      return HAL_OK;
    default:
      return HAL_ERROR;
  }
}

static HAL_StatusTypeDef validate_config(const ad9708_channel_config_t *config)
{
  if (config == NULL)
  {
    return HAL_ERROR;
  }
  if ((validate_points(config->point_count) != HAL_OK) ||
      (config->step_q16 == 0UL) ||
      (config->step_q16 > AD9708_MAX_OUTPUT_HZ) ||
      (config->phase_offset >= AD9708_PHASE_FULL_SCALE) ||
      (config->waveform > AD9708_WAVE_PULSE))
  {
    return HAL_ERROR;
  }
  return HAL_OK;
}

static uint64_t frequency_to_ftw(uint32_t freq_hz, uint32_t sample_hz)
{
  uint32_t words[3];
  uint64_t quotient = 0ULL;
  uint64_t remainder = 0ULL;

  if (sample_hz == 0UL)
  {
    sample_hz = AD9708_DEFAULT_SAMPLE_HZ;
  }

  words[0] = freq_hz;
  words[1] = 0UL;
  words[2] = sample_hz / 2UL;
  for (int32_t bit = 95; bit >= 0; --bit)
  {
    uint32_t word = words[2U - ((uint32_t)bit / 32U)];
    uint32_t bit_value = (word >> ((uint32_t)bit & 31U)) & 1UL;
    remainder = (remainder << 1) | bit_value;
    if (remainder >= sample_hz)
    {
      remainder -= sample_hz;
      if (bit < 64)
      {
        quotient |= 1ULL << (uint32_t)bit;
      }
    }
  }
  return quotient;
}

static uint32_t phase12_to_phase32(uint16_t phase_offset)
{
  return ((uint32_t)phase_offset) << 20;
}

static HAL_StatusTypeDef read_sample_hz(ad9708_bus_t *bus, uint32_t *sample_hz)
{
  uint32_t value;

  if (ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_SAMPLE_CLOCK_HZ),
                    &value) != HAL_OK)
  {
    return HAL_ERROR;
  }
  *sample_hz = (value != 0UL) ? value : AD9708_DEFAULT_SAMPLE_HZ;
  return HAL_OK;
}

static HAL_StatusTypeDef write_ftw(ad9708_bus_t *bus,
                                   ad9708_channel_id_t channel,
                                   uint32_t freq_hz)
{
  uint32_t sample_hz;
  uint64_t ftw;
  uint32_t lo_addr;
  uint32_t hi_addr;

  if (read_sample_hz(bus, &sample_hz) != HAL_OK)
  {
    return HAL_ERROR;
  }
  ftw = frequency_to_ftw(freq_hz, sample_hz);
  lo_addr = (channel == AD9708_CH1) ? AC7100B_AD_DA_REG_DAC1_FREQ_WORD_LO :
                                      AC7100B_AD_DA_REG_DAC2_FREQ_WORD_LO;
  hi_addr = (channel == AD9708_CH1) ? AC7100B_AD_DA_REG_DAC1_FREQ_WORD_HI :
                                      AC7100B_AD_DA_REG_DAC2_FREQ_WORD_HI;

  if (ad9708_write32(bus, AC7100B_AD_DA_ADDR(lo_addr), (uint32_t)ftw) != HAL_OK)
  {
    return HAL_ERROR;
  }
  return ad9708_write32(bus, AC7100B_AD_DA_ADDR(hi_addr), (uint32_t)(ftw >> 32));
}

HAL_StatusTypeDef ad9708_bus_init(ad9708_bus_t *bus,
                                  ad9708_bus_id_t bus_id,
                                  volatile uint32_t *last_hal_status)
{
  SPI_HandleTypeDef *hspi;
  GPIO_TypeDef *cs_port;
  uint16_t cs_pin;

  if (bus == NULL)
  {
    return HAL_ERROR;
  }

  if (bus_id == AD9708_BUS_SPI4)
  {
    hspi = &hspi4;
    cs_port = FPGA_AXIL_SPI4_CS_PORT;
    cs_pin = FPGA_AXIL_SPI4_CS_PIN;
  }
  else if (bus_id == AD9708_BUS_SPI5)
  {
    hspi = &hspi5;
    cs_port = FPGA_AXIL_SPI5_CS_PORT;
    cs_pin = FPGA_AXIL_SPI5_CS_PIN;
  }
  else
  {
    return HAL_ERROR;
  }

  if (fpga_axil_configure_spi(hspi, last_hal_status) != HAL_OK)
  {
    return HAL_ERROR;
  }
  fpga_axil_channel_init(&bus->axil, hspi, cs_port, cs_pin, last_hal_status);
  bus->point_count[AD9708_CH1] = AD9708_POINTS_1024;
  bus->point_count[AD9708_CH2] = AD9708_POINTS_1024;
  return HAL_OK;
}

HAL_StatusTypeDef ad9708_read32(ad9708_bus_t *bus, uint32_t address, uint32_t *data)
{
  return (bus == NULL) ? HAL_ERROR : fpga_axil_read32(&bus->axil, address, data);
}

HAL_StatusTypeDef ad9708_write32(ad9708_bus_t *bus, uint32_t address, uint32_t data)
{
  return (bus == NULL) ? HAL_ERROR : fpga_axil_write32(&bus->axil, address, data, 0x0FU);
}

HAL_StatusTypeDef ad9708_configure_channel(ad9708_bus_t *bus,
                                           ad9708_channel_id_t channel,
                                           const ad9708_channel_config_t *config)
{
  uint32_t cfg_addr;
  uint32_t phase_addr;
  uint32_t awg_cfg_addr;
  uint32_t cfg;

  if ((bus == NULL) || (validate_channel(channel) != HAL_OK) ||
      (validate_config(config) != HAL_OK))
  {
    return HAL_ERROR;
  }

  cfg_addr = (channel == AD9708_CH1) ? AC7100B_AD_DA_REG_DAC1_CFG :
                                      AC7100B_AD_DA_REG_DAC2_CFG;
  phase_addr = (channel == AD9708_CH1) ? AC7100B_AD_DA_REG_DAC1_PHASE_OFFSET :
                                        AC7100B_AD_DA_REG_DAC2_PHASE_OFFSET;
  awg_cfg_addr = (channel == AD9708_CH1) ? AC7100B_AD_DA_REG_DAC1_AWG_CFG :
                                          AC7100B_AD_DA_REG_DAC2_AWG_CFG;

  cfg = AC7100B_DAC_CFG_VALUE(1U, config->amplitude, config->offset);

  if (ad9708_write32(bus, AC7100B_AD_DA_ADDR(cfg_addr), cfg) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (ad9708_write32(bus, AC7100B_AD_DA_ADDR(phase_addr),
                     phase12_to_phase32(config->phase_offset)) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (write_ftw(bus, channel, config->step_q16) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (ad9708_write32(bus, AC7100B_AD_DA_ADDR(awg_cfg_addr),
                     (uint32_t)config->waveform & 0x3UL) != HAL_OK)
  {
    return HAL_ERROR;
  }

  bus->point_count[channel] = config->point_count;
  return HAL_OK;
}

HAL_StatusTypeDef ad9708_generate(ad9708_bus_t *bus, ad9708_channel_id_t channel)
{
  if ((bus == NULL) || (validate_channel(channel) != HAL_OK))
  {
    return HAL_ERROR;
  }
  return HAL_OK;
}

HAL_StatusTypeDef ad9708_commit(ad9708_bus_t *bus, ad9708_channel_id_t channel)
{
  if ((bus == NULL) || (validate_channel(channel) != HAL_OK))
  {
    return HAL_ERROR;
  }
  return HAL_OK;
}

HAL_StatusTypeDef ad9708_commit_all(ad9708_bus_t *bus)
{
  return (bus == NULL) ? HAL_ERROR :
         ad9708_write32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_AWG_CONTROL),
                        AC7100B_AWG_CONTROL_SYNC_START);
}

HAL_StatusTypeDef ad9708_start(ad9708_bus_t *bus)
{
  if (bus == NULL)
  {
    return HAL_ERROR;
  }
  if (ad9708_write32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_CONTROL),
                     AC7100B_CONTROL_ENABLE) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (ad9708_write32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_MODE),
                     AC7100B_MODE_AWG) != HAL_OK)
  {
    return HAL_ERROR;
  }
  return ad9708_write32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_AWG_CONTROL),
                        AC7100B_AWG_CONTROL_SYNC_START);
}

HAL_StatusTypeDef ad9708_stop(ad9708_bus_t *bus)
{
  return (bus == NULL) ? HAL_ERROR :
         ad9708_write32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_CONTROL),
                        AC7100B_CONTROL_ENABLE | AC7100B_CONTROL_STOP);
}

HAL_StatusTypeDef ad9708_clear_error(ad9708_bus_t *bus)
{
  return (bus == NULL) ? HAL_ERROR :
         ad9708_write32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_CONTROL),
                        AC7100B_CONTROL_CLEAR_STATUS);
}

HAL_StatusTypeDef ad9708_get_status(ad9708_bus_t *bus, uint32_t *status)
{
  return ad9708_read32(bus, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_STATUS), status);
}

HAL_StatusTypeDef ad9708_wait_not_busy(ad9708_bus_t *bus, uint32_t timeout_ms)
{
  uint32_t start = HAL_GetTick();
  uint32_t status;

  do
  {
    if (ad9708_get_status(bus, &status) != HAL_OK)
    {
      return HAL_ERROR;
    }
    if ((status & AC7100B_STATUS_MMCM_LOCKED) != 0UL)
    {
      return HAL_OK;
    }
  } while ((HAL_GetTick() - start) < timeout_ms);

  return HAL_TIMEOUT;
}

HAL_StatusTypeDef ad9708_table_write(ad9708_bus_t *bus,
                                     ad9708_channel_id_t channel,
                                     uint16_t index,
                                     uint8_t sample)
{
  (void)bus;
  (void)channel;
  (void)index;
  (void)sample;
  return HAL_ERROR;
}

HAL_StatusTypeDef ad9708_table_read(ad9708_bus_t *bus,
                                    ad9708_channel_id_t channel,
                                    uint8_t buffer,
                                    uint16_t index,
                                    uint8_t *sample)
{
  (void)bus;
  (void)channel;
  (void)buffer;
  (void)index;
  (void)sample;
  return HAL_ERROR;
}

uint32_t ad9708_step_from_frequency(uint32_t dac_clk_hz,
                                    uint32_t output_hz,
                                    ad9708_point_count_t point_count)
{
  (void)dac_clk_hz;

  if ((output_hz == 0UL) || (output_hz > AD9708_MAX_OUTPUT_HZ) ||
      (validate_points(point_count) != HAL_OK))
  {
    return 0UL;
  }
  return output_hz;
}
