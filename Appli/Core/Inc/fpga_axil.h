/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    fpga_axil.h
  * @brief   AXI-Lite access to FPGA registers over the existing SPI protocol.
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __FPGA_AXIL_H__
#define __FPGA_AXIL_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>

#define FPGA_AXIL_SPI2_CS_PORT GPIOC
#define FPGA_AXIL_SPI2_CS_PIN  GPIO_PIN_1
#define FPGA_AXIL_SPI3_CS_PORT GPIOD
#define FPGA_AXIL_SPI3_CS_PIN  GPIO_PIN_7
#define FPGA_AXIL_SPI4_CS_PORT GPIOE
#define FPGA_AXIL_SPI4_CS_PIN  GPIO_PIN_11
#define FPGA_AXIL_SPI5_CS_PORT GPIOH
#define FPGA_AXIL_SPI5_CS_PIN  GPIO_PIN_6

typedef enum
{
  FPGA_AXIL_BUS_SPI2 = 2,
  FPGA_AXIL_BUS_SPI3 = 3,
  FPGA_AXIL_BUS_SPI4 = 4,
  FPGA_AXIL_BUS_SPI5 = 5
} fpga_axil_bus_id_t;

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
  volatile uint32_t *last_hal_status;
} fpga_axil_channel_t;

/* Link-quality gauges: transient glitches absorbed by transaction retry vs
 * transactions that failed even after all retries. */
extern volatile uint32_t g_fpga_axil_txn_retry_count;
extern volatile uint32_t g_fpga_axil_txn_fail_count;

void fpga_axil_channel_init(fpga_axil_channel_t *ch,
                            SPI_HandleTypeDef *hspi,
                            GPIO_TypeDef *cs_port,
                            uint16_t cs_pin,
                            volatile uint32_t *last_hal_status);
HAL_StatusTypeDef fpga_axil_configure_spi(SPI_HandleTypeDef *hspi,
                                          volatile uint32_t *last_hal_status);
HAL_StatusTypeDef fpga_axil_channel_init_bus(fpga_axil_channel_t *ch,
                                             fpga_axil_bus_id_t bus_id,
                                             volatile uint32_t *last_hal_status);
HAL_StatusTypeDef fpga_axil_read32(fpga_axil_channel_t *ch,
                                   uint32_t address,
                                   uint32_t *data);
HAL_StatusTypeDef fpga_axil_write32(fpga_axil_channel_t *ch,
                                    uint32_t address,
                                    uint32_t data,
                                    uint8_t strobe);
HAL_StatusTypeDef fpga_axil_scope_read_block(fpga_axil_channel_t *ch,
                                             uint32_t read_addr_reg,
                                             uint32_t data_a_reg,
                                             uint32_t data_b_reg,
                                             uint32_t start_index,
                                             uint32_t count,
                                             uint8_t *samples_a,
                                             uint8_t *samples_b);

#ifdef __cplusplus
}
#endif

#endif /* __FPGA_AXIL_H__ */
