/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    gpdma.c
  * @brief   This file provides code for the configuration
  *          of the GPDMA instances.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "gpdma.h"

/* USER CODE BEGIN 0 */

#define GPDMA_CACHE_LINE_SIZE  32U

static uint32_t gpdma_cache_start(const void *buffer)
{
  return ((uint32_t)buffer) & ~(GPDMA_CACHE_LINE_SIZE - 1U);
}

static int32_t gpdma_cache_size(const void *buffer, uint32_t length)
{
  uint32_t start = gpdma_cache_start(buffer);
  uint32_t end = (((uint32_t)buffer + length + GPDMA_CACHE_LINE_SIZE - 1U) &
                  ~(GPDMA_CACHE_LINE_SIZE - 1U));
  return (int32_t)(end - start);
}

static uint32_t gpdma_buffer_is_noncacheable(const void *buffer, uint32_t length)
{
  uint32_t start = (uint32_t)buffer;
  uint32_t end = start + length;
  uint32_t nc_start = (uint32_t)&__snoncacheable;
  uint32_t nc_end = (uint32_t)&__enoncacheable;

  /* HyperRAM is configured Non-cacheable by sys_mpu_config(). */
  if ((start >= 0x90000000UL) && (end <= 0x91000000UL) && (end >= start))
  {
    return 1U;
  }

  return ((start >= nc_start) && (end <= nc_end) && (end >= start)) ? 1U : 0U;
}

/* USER CODE END 0 */

/* GPDMA1 init function */
void MX_GPDMA1_Init(void)
{

  /* USER CODE BEGIN GPDMA1_Init 0 */

  /* CubeMX 6.15 currently creates this file but leaves the controller clock
   * and channel NVIC setup empty for this STM32N6 multi-context project.
   * Keep the required setup inside a USER CODE block so regeneration cannot
   * silently remove it. */
  __HAL_RCC_GPDMA1_CLK_ENABLE();

  /* GPDMA1 interrupt Init */
  HAL_NVIC_SetPriority(GPDMA1_Channel0_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(GPDMA1_Channel0_IRQn);
  HAL_NVIC_SetPriority(GPDMA1_Channel1_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(GPDMA1_Channel1_IRQn);
  HAL_NVIC_SetPriority(GPDMA1_Channel2_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(GPDMA1_Channel2_IRQn);
  HAL_NVIC_SetPriority(GPDMA1_Channel3_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(GPDMA1_Channel3_IRQn);
  HAL_NVIC_SetPriority(GPDMA1_Channel4_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(GPDMA1_Channel4_IRQn);
  HAL_NVIC_SetPriority(GPDMA1_Channel5_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(GPDMA1_Channel5_IRQn);
  HAL_NVIC_SetPriority(GPDMA1_Channel6_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(GPDMA1_Channel6_IRQn);
  HAL_NVIC_SetPriority(GPDMA1_Channel7_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(GPDMA1_Channel7_IRQn);

  /* USER CODE END GPDMA1_Init 0 */

  /* Peripheral clock enable */
  __HAL_RCC_GPDMA1_CLK_ENABLE();

  /* GPDMA1 interrupt Init */
    HAL_NVIC_SetPriority(GPDMA1_Channel0_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(GPDMA1_Channel0_IRQn);
    HAL_NVIC_SetPriority(GPDMA1_Channel1_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(GPDMA1_Channel1_IRQn);
    HAL_NVIC_SetPriority(GPDMA1_Channel2_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(GPDMA1_Channel2_IRQn);
    HAL_NVIC_SetPriority(GPDMA1_Channel3_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(GPDMA1_Channel3_IRQn);
    HAL_NVIC_SetPriority(GPDMA1_Channel4_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(GPDMA1_Channel4_IRQn);
    HAL_NVIC_SetPriority(GPDMA1_Channel5_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(GPDMA1_Channel5_IRQn);
    HAL_NVIC_SetPriority(GPDMA1_Channel6_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(GPDMA1_Channel6_IRQn);
    HAL_NVIC_SetPriority(GPDMA1_Channel7_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(GPDMA1_Channel7_IRQn);
    HAL_NVIC_SetPriority(GPDMA1_Channel8_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(GPDMA1_Channel8_IRQn);

  /* USER CODE BEGIN GPDMA1_Init 1 */

  /* USER CODE END GPDMA1_Init 1 */
  /* USER CODE BEGIN GPDMA1_Init 2 */

  /* USER CODE END GPDMA1_Init 2 */

}

/* USER CODE BEGIN 1 */

void gpdma_prepare_tx_buffer(const void *buffer, uint32_t length)
{
  if ((buffer == NULL) || (length == 0U) ||
      (gpdma_buffer_is_noncacheable(buffer, length) != 0U))
  {
    return;
  }

  SCB_CleanDCache_by_Addr((uint32_t *)gpdma_cache_start(buffer),
                          gpdma_cache_size(buffer, length));
  __DSB();
}

void gpdma_prepare_rx_buffer(void *buffer, uint32_t length)
{
  if ((buffer == NULL) || (length == 0U) ||
      (gpdma_buffer_is_noncacheable(buffer, length) != 0U))
  {
    return;
  }

  SCB_CleanInvalidateDCache_by_Addr((uint32_t *)gpdma_cache_start(buffer),
                                    gpdma_cache_size(buffer, length));
  __DSB();
}

void gpdma_complete_rx_buffer(void *buffer, uint32_t length)
{
  if ((buffer == NULL) || (length == 0U) ||
      (gpdma_buffer_is_noncacheable(buffer, length) != 0U))
  {
    return;
  }

  __DSB();
  SCB_InvalidateDCache_by_Addr((uint32_t *)gpdma_cache_start(buffer),
                               gpdma_cache_size(buffer, length));
  __DSB();
}

/* USER CODE END 1 */

