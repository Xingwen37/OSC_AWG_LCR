/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    ad9708.h
  * @brief   AD9708 waveform generator control over FPGA AXI-Lite/SPI bridge.
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __AD9708_H__
#define __AD9708_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "fpga_axil.h"
#include <stdint.h>

#define AD9708_POINT_MAX 4096U

typedef enum
{
  AD9708_BUS_SPI2 = 2,
  AD9708_BUS_SPI3 = 3,
  AD9708_BUS_SPI4 = 4,
  AD9708_BUS_SPI5 = 5
} ad9708_bus_id_t;

typedef enum
{
  AD9708_CH1 = 0,
  AD9708_CH2 = 1
} ad9708_channel_id_t;

typedef enum
{
  AD9708_WAVE_SINE = 0,
  AD9708_WAVE_SQUARE = 1,
  AD9708_WAVE_SAW = 2,
  AD9708_WAVE_PULSE = 3
} ad9708_waveform_t;

typedef enum
{
  AD9708_POINTS_16 = 16,
  AD9708_POINTS_64 = 64,
  AD9708_POINTS_256 = 256,
  AD9708_POINTS_1024 = 1024,
  AD9708_POINTS_4096 = 4096
} ad9708_point_count_t;

typedef struct
{
  fpga_axil_channel_t axil;
  ad9708_point_count_t point_count[2];
} ad9708_bus_t;

typedef struct
{
  ad9708_waveform_t waveform;
  ad9708_point_count_t point_count;
  uint8_t amplitude;
  uint8_t offset;
  uint8_t duty;
  uint16_t phase_offset;
  /* Compatibility field name. With ac7100b_ad_da_regs v0x00040000 this carries
   * the desired output frequency in Hz, not the retired waveform-table Q16 step. */
  uint32_t step_q16;
} ad9708_channel_config_t;

HAL_StatusTypeDef ad9708_bus_init(ad9708_bus_t *bus,
                                  ad9708_bus_id_t bus_id,
                                  volatile uint32_t *last_hal_status);
HAL_StatusTypeDef ad9708_read32(ad9708_bus_t *bus, uint32_t address, uint32_t *data);
HAL_StatusTypeDef ad9708_write32(ad9708_bus_t *bus, uint32_t address, uint32_t data);
HAL_StatusTypeDef ad9708_configure_channel(ad9708_bus_t *bus,
                                           ad9708_channel_id_t channel,
                                           const ad9708_channel_config_t *config);
HAL_StatusTypeDef ad9708_generate(ad9708_bus_t *bus, ad9708_channel_id_t channel);
HAL_StatusTypeDef ad9708_commit(ad9708_bus_t *bus, ad9708_channel_id_t channel);
HAL_StatusTypeDef ad9708_commit_all(ad9708_bus_t *bus);
HAL_StatusTypeDef ad9708_start(ad9708_bus_t *bus);
HAL_StatusTypeDef ad9708_stop(ad9708_bus_t *bus);
HAL_StatusTypeDef ad9708_clear_error(ad9708_bus_t *bus);
HAL_StatusTypeDef ad9708_get_status(ad9708_bus_t *bus, uint32_t *status);
HAL_StatusTypeDef ad9708_wait_not_busy(ad9708_bus_t *bus, uint32_t timeout_ms);
HAL_StatusTypeDef ad9708_table_write(ad9708_bus_t *bus,
                                     ad9708_channel_id_t channel,
                                     uint16_t index,
                                     uint8_t sample);
HAL_StatusTypeDef ad9708_table_read(ad9708_bus_t *bus,
                                    ad9708_channel_id_t channel,
                                    uint8_t buffer,
                                    uint16_t index,
                                    uint8_t *sample);
uint32_t ad9708_step_from_frequency(uint32_t dac_clk_hz,
                                    uint32_t output_hz,
                                    ad9708_point_count_t point_count);

#ifdef __cplusplus
}
#endif

#endif /* __AD9708_H__ */
