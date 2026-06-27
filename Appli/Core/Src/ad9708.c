/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    ad9708.c
  * @brief   AD9708 waveform generator control over FPGA AXI-Lite/SPI bridge.
  ******************************************************************************
  */
/* USER CODE END Header */

#include "ad9708.h"

#include "spi.h"

#define AD_DA_BASE                  0x00200000UL
#define AD9708_CONTROL             (AD_DA_BASE + 0x40UL)
#define AD9708_CH1_CFG0            (AD_DA_BASE + 0x44UL)
#define AD9708_CH1_CFG1            (AD_DA_BASE + 0x48UL)
#define AD9708_CH1_STEP            (AD_DA_BASE + 0x4CUL)
#define AD9708_CH2_CFG0            (AD_DA_BASE + 0x50UL)
#define AD9708_CH2_CFG1            (AD_DA_BASE + 0x54UL)
#define AD9708_CH2_STEP            (AD_DA_BASE + 0x58UL)
#define AD9708_TABLE_ADDR          (AD_DA_BASE + 0x5CUL)
#define AD9708_TABLE_DATA          (AD_DA_BASE + 0x60UL)
#define AD9708_TABLE_CMD           (AD_DA_BASE + 0x64UL)
#define AD9708_STATUS              (AD_DA_BASE + 0x68UL)
#define AD9708_TABLE_READ_DATA     (AD_DA_BASE + 0x70UL)
#define AD9708_TABLE_STATUS        (AD_DA_BASE + 0x74UL)

#define AD9708_CTRL_ENABLE         (1UL << 0)
#define AD9708_CTRL_START          (1UL << 1)
#define AD9708_CTRL_STOP           (1UL << 2)
#define AD9708_CTRL_GENERATE_A     (1UL << 3)
#define AD9708_CTRL_GENERATE_B     (1UL << 4)
#define AD9708_CTRL_COMMIT_A       (1UL << 5)
#define AD9708_CTRL_COMMIT_B       (1UL << 6)
#define AD9708_CTRL_COMMIT_ALL     (1UL << 7)
#define AD9708_CTRL_CLEAR_ERROR    (1UL << 8)
#define AD9708_STATUS_BUSY         (1UL << 0)
#define AD9708_TABLE_STATUS_VALID  (1UL << 1)
#define AD9708_TABLE_STATUS_ERROR  (1UL << 2)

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
      (config->step_q16 >= ((uint32_t)config->point_count << 16)) ||
      (config->phase_offset > 4095U) ||
      (config->waveform > AD9708_WAVE_PULSE))
  {
    return HAL_ERROR;
  }
  return HAL_OK;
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
  uint32_t cfg0;
  uint32_t cfg1;
  uint32_t cfg0_addr;
  uint32_t cfg1_addr;
  uint32_t step_addr;

  if ((bus == NULL) || (validate_channel(channel) != HAL_OK) ||
      (validate_config(config) != HAL_OK))
  {
    return HAL_ERROR;
  }

  cfg0_addr = (channel == AD9708_CH1) ? AD9708_CH1_CFG0 : AD9708_CH2_CFG0;
  cfg1_addr = (channel == AD9708_CH1) ? AD9708_CH1_CFG1 : AD9708_CH2_CFG1;
  step_addr = (channel == AD9708_CH1) ? AD9708_CH1_STEP : AD9708_CH2_STEP;
  cfg0 = ((uint32_t)config->waveform & 0x7UL) |
         ((uint32_t)config->point_count << 3) |
         ((uint32_t)config->amplitude << 16) |
         ((uint32_t)config->offset << 24);
  cfg1 = ((uint32_t)config->duty) |
         (((uint32_t)config->phase_offset & 0x0FFFUL) << 8);

  if (ad9708_write32(bus, cfg0_addr, cfg0) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (ad9708_write32(bus, cfg1_addr, cfg1) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (ad9708_write32(bus, step_addr, config->step_q16) != HAL_OK)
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
  return ad9708_write32(bus, AD9708_CONTROL,
                        AD9708_CTRL_ENABLE |
                        ((channel == AD9708_CH1) ? AD9708_CTRL_GENERATE_A :
                                                   AD9708_CTRL_GENERATE_B));
}

HAL_StatusTypeDef ad9708_commit(ad9708_bus_t *bus, ad9708_channel_id_t channel)
{
  if ((bus == NULL) || (validate_channel(channel) != HAL_OK))
  {
    return HAL_ERROR;
  }
  return ad9708_write32(bus, AD9708_CONTROL,
                        AD9708_CTRL_ENABLE |
                        ((channel == AD9708_CH1) ? AD9708_CTRL_COMMIT_A :
                                                   AD9708_CTRL_COMMIT_B));
}

HAL_StatusTypeDef ad9708_commit_all(ad9708_bus_t *bus)
{
  return (bus == NULL) ? HAL_ERROR :
         ad9708_write32(bus, AD9708_CONTROL,
                        AD9708_CTRL_ENABLE | AD9708_CTRL_COMMIT_ALL);
}

HAL_StatusTypeDef ad9708_start(ad9708_bus_t *bus)
{
  return (bus == NULL) ? HAL_ERROR :
         ad9708_write32(bus, AD9708_CONTROL,
                        AD9708_CTRL_ENABLE | AD9708_CTRL_START);
}

HAL_StatusTypeDef ad9708_stop(ad9708_bus_t *bus)
{
  return (bus == NULL) ? HAL_ERROR :
         ad9708_write32(bus, AD9708_CONTROL,
                        AD9708_CTRL_ENABLE | AD9708_CTRL_STOP);
}

HAL_StatusTypeDef ad9708_clear_error(ad9708_bus_t *bus)
{
  return (bus == NULL) ? HAL_ERROR :
         ad9708_write32(bus, AD9708_CONTROL,
                        AD9708_CTRL_ENABLE | AD9708_CTRL_CLEAR_ERROR);
}

HAL_StatusTypeDef ad9708_get_status(ad9708_bus_t *bus, uint32_t *status)
{
  return ad9708_read32(bus, AD9708_STATUS, status);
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
    if ((status & AD9708_STATUS_BUSY) == 0UL)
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
  uint32_t addr;

  if ((bus == NULL) || (validate_channel(channel) != HAL_OK) ||
      (index >= (uint16_t)bus->point_count[channel]))
  {
    return HAL_ERROR;
  }

  addr = ((uint32_t)channel) | ((uint32_t)index << 4);
  if (ad9708_write32(bus, AD9708_TABLE_ADDR, addr) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (ad9708_write32(bus, AD9708_TABLE_DATA, sample) != HAL_OK)
  {
    return HAL_ERROR;
  }
  return ad9708_write32(bus, AD9708_TABLE_CMD, 0x1UL);
}

HAL_StatusTypeDef ad9708_table_read(ad9708_bus_t *bus,
                                    ad9708_channel_id_t channel,
                                    uint8_t buffer,
                                    uint16_t index,
                                    uint8_t *sample)
{
  uint32_t start;
  uint32_t status;
  uint32_t data;
  uint32_t addr;

  if ((bus == NULL) || (sample == NULL) ||
      (validate_channel(channel) != HAL_OK) ||
      (buffer > 1U) || (index >= (uint16_t)bus->point_count[channel]))
  {
    return HAL_ERROR;
  }

  addr = ((uint32_t)channel) | ((uint32_t)(buffer & 1U) << 1) |
         ((uint32_t)index << 4);
  if (ad9708_write32(bus, AD9708_TABLE_ADDR, addr) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (ad9708_write32(bus, AD9708_TABLE_CMD, 0x2UL) != HAL_OK)
  {
    return HAL_ERROR;
  }

  start = HAL_GetTick();
  do
  {
    if (ad9708_read32(bus, AD9708_TABLE_STATUS, &status) != HAL_OK)
    {
      return HAL_ERROR;
    }
    if ((status & AD9708_TABLE_STATUS_ERROR) != 0UL)
    {
      return HAL_ERROR;
    }
    if ((status & AD9708_TABLE_STATUS_VALID) != 0UL)
    {
      if (ad9708_read32(bus, AD9708_TABLE_READ_DATA, &data) != HAL_OK)
      {
        return HAL_ERROR;
      }
      *sample = (uint8_t)data;
      return HAL_OK;
    }
  } while ((HAL_GetTick() - start) < 100U);

  return HAL_TIMEOUT;
}

uint32_t ad9708_step_from_frequency(uint32_t dac_clk_hz,
                                    uint32_t output_hz,
                                    ad9708_point_count_t point_count)
{
  uint64_t numerator;
  uint64_t result;

  if ((dac_clk_hz == 0UL) || (output_hz == 0UL) ||
      (validate_points(point_count) != HAL_OK))
  {
    return 0UL;
  }
  numerator = (uint64_t)output_hz * (uint64_t)point_count * 65536ULL;
  result = (numerator + (dac_clk_hz / 2UL)) / dac_clk_hz;
  if ((result == 0ULL) || (result >= ((uint64_t)point_count << 16)))
  {
    return 0UL;
  }
  return (uint32_t)result;
}
