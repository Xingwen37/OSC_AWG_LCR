/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    fpga_spi_loopback.c
 * @brief   Software SPI4 GPIO diagnostic against FPGA fixed-response slave.
  ******************************************************************************
  */
/* USER CODE END Header */

#include "fpga_spi_loopback.h"

#include "gpio.h"

volatile uint32_t g_fpga_spi4_sw_sample_count;
volatile uint32_t g_fpga_spi4_sw_result;
volatile uint32_t g_fpga_spi4_sw_mismatch_mask;
volatile uint32_t g_fpga_spi4_sw_delay_cycles;
volatile uint8_t g_fpga_spi4_sw_tx[FPGA_SPI4_SW_FRAME_LEN];
volatile uint8_t g_fpga_spi4_sw_rx[FPGA_SPI4_SW_FRAME_LEN];

static void configure_spi4_gpio_bitbang(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();

  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_12, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_11, GPIO_PIN_SET);

  GPIO_InitStruct.Pin = GPIO_PIN_11 | GPIO_PIN_12;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_7;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_6;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
}

static void spi4_sw_delay(void)
{
  for (volatile uint32_t i = 0U; i < g_fpga_spi4_sw_delay_cycles; ++i)
  {
    __NOP();
  }
}

static uint8_t spi4_sw_transfer_byte(uint8_t tx_byte)
{
  uint8_t rx_byte = 0U;

  for (int32_t bit = 7; bit >= 0; --bit)
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7,
                      ((tx_byte & (1U << bit)) != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    spi4_sw_delay();
    HAL_GPIO_WritePin(GPIOE, GPIO_PIN_12, GPIO_PIN_SET);
    spi4_sw_delay();
    rx_byte <<= 1;
    if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_6) == GPIO_PIN_SET)
    {
      rx_byte |= 1U;
    }
    HAL_GPIO_WritePin(GPIOE, GPIO_PIN_12, GPIO_PIN_RESET);
    spi4_sw_delay();
  }

  return rx_byte;
}

void fpga_spi_loopback_init(void)
{
  g_fpga_spi4_sw_sample_count = 0U;
  g_fpga_spi4_sw_result = FPGA_SPI_TEST_IDLE;
  g_fpga_spi4_sw_mismatch_mask = 0U;
  g_fpga_spi4_sw_delay_cycles = 400U;

  for (uint32_t i = 0U; i < FPGA_SPI4_SW_FRAME_LEN; ++i)
  {
    g_fpga_spi4_sw_tx[i] = 0U;
    g_fpga_spi4_sw_rx[i] = 0U;
  }

  configure_spi4_gpio_bitbang();

  (void)fpga_spi_loopback_selftest();
}

fpga_spi_loopback_result_t fpga_spi_loopback_selftest(void)
{
  static const uint8_t tx_frame[FPGA_SPI4_SW_FRAME_LEN] = {0xA5U, 0x5AU, 0x3CU, 0x00U};
  static const uint8_t expect_frame[FPGA_SPI4_SW_FRAME_LEN] = {0xC3U, 0x3CU, 0x5EU, 0xA5U};
  uint32_t mismatch_mask = 0U;

  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_12, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_11, GPIO_PIN_SET);
  spi4_sw_delay();

  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_11, GPIO_PIN_RESET);
  spi4_sw_delay();

  for (uint32_t i = 0U; i < FPGA_SPI4_SW_FRAME_LEN; ++i)
  {
    g_fpga_spi4_sw_tx[i] = tx_frame[i];
    g_fpga_spi4_sw_rx[i] = spi4_sw_transfer_byte(tx_frame[i]);
    if (g_fpga_spi4_sw_rx[i] != expect_frame[i])
    {
      mismatch_mask |= (1UL << i);
    }
  }

  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_11, GPIO_PIN_SET);

  g_fpga_spi4_sw_mismatch_mask = mismatch_mask;
  g_fpga_spi4_sw_sample_count++;
  g_fpga_spi4_sw_result = (mismatch_mask == 0U) ? FPGA_SPI_TEST_PASS : FPGA_SPI_TEST_FAIL;

  while (1)
  {
    __NOP();
  }
}
