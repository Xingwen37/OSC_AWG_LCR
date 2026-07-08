/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
#include "main.h"
#include "dma2d.h"
#include "gpdma.h"
#include "i2c.h"
#include "ltdc.h"
#include "sdmmc.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"
#include "xspi.h"
#include "xspim.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "./RGBLCD/rgblcd.h"
#include "hyperram.h"
#include "sys.h"
#include <stdio.h>
#include <string.h>

#include "lv_port_disp.h"
#include "lv_port_indev.h"
#include "lvgl.h"
#include "core/ui_kernel.h"
#include "tp_reset.h"
#include "ad9288_test.h"
#include "ad9708_test.h"
#include "dac8562_test.h"
#include "fs_sdnand_test.h"
#include "fpga_spi_connectivity_test.h"
#include "ad_da_spi_entry_test.h"
#include "fpga_spi_loopback.h"
#include "tx_api.h"
#include "aiwb2.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* Skip MX_XSPI1_Init() in Release builds only.
 *
 * Release (Flash boot via FSBL): FSBL already initializes XSPI1 (HyperRAM)
 * before jumping to Appli. Re-init here corrupts the live interface and the
 * HAL_XSPI poll loop hangs, wedging the chip and locking SWD.
 *
 * Debug (load-to-RAM via debugger): code is loaded straight to internal RAM
 * with no FSBL stage, so XSPI1 is in reset default state and MX_XSPI1_Init()
 * must run normally �?both for HyperRAM access and to keep XSPIM state
 * consistent with what other peripheral inits expect.
 *
 * The DEBUG macro is set by `$<$<CONFIG:Debug>:DEBUG>` in mx-generated.cmake. */
#ifndef DEBUG
#define MX_XSPI1_Init() ((void)0)
#endif
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
#ifndef FPGA_SPI_GPDMA_STARTUP_TEST
#define FPGA_SPI_GPDMA_STARTUP_TEST 0
#endif

#ifndef FPGA_SPI_GPDMA_A_SPI_BUS
#define FPGA_SPI_GPDMA_A_SPI_BUS 2
#endif

#ifndef FPGA_SPI_GPDMA_B_SPI_BUS
#define FPGA_SPI_GPDMA_B_SPI_BUS 3
#endif

#ifndef FPGA_SPI_CONNECTIVITY_STARTUP_TEST
#define FPGA_SPI_CONNECTIVITY_STARTUP_TEST 0
#endif

#ifndef AD_DA_SPI_ENTRY_STARTUP_TEST
#define AD_DA_SPI_ENTRY_STARTUP_TEST 0
#endif

#ifndef DAC8562_CLOSED_LOOP_STARTUP_TEST
#define DAC8562_CLOSED_LOOP_STARTUP_TEST 0
#endif

#ifndef DAC8562_TEST_SPI_BUS
#define DAC8562_TEST_SPI_BUS 2
#endif

#ifndef AD9708_FULL_STARTUP_TEST
#define AD9708_FULL_STARTUP_TEST 0
#endif

#ifndef AD9708_TEST_SPI_BUS
#define AD9708_TEST_SPI_BUS 4
#endif

#ifndef AD9708_SCOPE_SWEEP_TEST
#define AD9708_SCOPE_SWEEP_TEST 0
#endif

#ifndef AD9288_SCOPE_STARTUP_TEST
#define AD9288_SCOPE_STARTUP_TEST 0
#endif

#ifndef AD9288_TEST_SPI_BUS
#define AD9288_TEST_SPI_BUS 4
#endif

#ifndef FS_SDNAND_STARTUP_TEST
#define FS_SDNAND_STARTUP_TEST 0
#endif

#ifndef AIWB2_STARTUP_TEST
#define AIWB2_STARTUP_TEST 0
#endif


/* USER CODE END PM */
extern DMA_HandleTypeDef handle_GPDMA1_Channel0 ;
extern DMA_HandleTypeDef handle_GPDMA1_Channel1 ;
extern DMA_HandleTypeDef handle_GPDMA1_Channel2 ;
extern DMA_HandleTypeDef handle_GPDMA1_Channel3 ;
extern DMA_HandleTypeDef handle_GPDMA1_Channel4 ;
extern DMA_HandleTypeDef handle_GPDMA1_Channel5 ;
extern DMA_HandleTypeDef handle_GPDMA1_Channel6 ;
extern DMA_HandleTypeDef handle_GPDMA1_Channel7 ;
extern DMA_HandleTypeDef handle_GPDMA1_Channel8 ;

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
static void SystemIsolation_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* Wrap ui_kernel_tick (signature: void(void)) so LVGL's timer scheduler can
 * own it. Without this wrapper the only option is calling ui_kernel_tick from
 * the main loop every iteration, which fires the period_ms=0 modules
 * (sidebar / awg_param_modal / osc_meas_modal) thousands of times per second
 * and starves touch dispatch. As an LVGL timer the kernel tick runs at the
 * registered period, alongside indev read and render under one scheduler. */
static void ui_kernel_tick_lv_cb(lv_timer_t * t)
{
  (void)t;
  ui_kernel_tick();
}

/* LVGL TLSF 堆水位监�?—�?堆现在在内部 RAM �?._lvgl_heap �?256 KiB).
 * GDB watch 这三个变�?�?5 分钟确认 g_lvgl_heap_max_used < 200 KiB(206848 B).
 * 不走 printf —�?syscalls.c::_write 是空 stub,�?LVGL/lv_conf.h 注释.
 * volatile 防优�?—�?否则 Release �?dead-store 可能消失. */
volatile uint32_t g_lvgl_heap_max_used;
volatile uint32_t g_lvgl_heap_used;
volatile uint32_t g_lvgl_heap_free;
volatile aiwb2_status_t g_aiwb2_startup_status;
volatile aiwb2_status_t g_aiwb2_at_status;
volatile aiwb2_status_t g_aiwb2_gmr_status;
volatile aiwb2_status_t g_aiwb2_ate0_status;
volatile aiwb2_status_t g_aiwb2_cwmode_status;
volatile aiwb2_status_t g_aiwb2_cwjap_status;
volatile aiwb2_status_t g_aiwb2_cipmux_status;
volatile aiwb2_status_t g_aiwb2_cipserver_status;
volatile aiwb2_status_t g_aiwb2_cifsr_status;
volatile uint32_t g_aiwb2_startup_test_done;
volatile uint32_t g_aiwb2_gmr_len;
volatile uint32_t g_aiwb2_cifsr_len;
volatile char g_aiwb2_gmr_response[256];
volatile char g_aiwb2_cifsr_response[256];

static void lvgl_heap_monitor_cb(lv_timer_t * t)
{
    (void)t;
    lv_mem_monitor_t mon;
    lv_mem_monitor(&mon);
    g_lvgl_heap_used     = mon.used_cnt;
    g_lvgl_heap_max_used = mon.max_used;
    g_lvgl_heap_free     = mon.free_size;
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* Enable the CPU Cache */

  /* Enable I-Cache---------------------------------------------------------*/
  SCB_EnableICache();

  /* Enable D-Cache---------------------------------------------------------*/
  SCB_EnableDCache();

  /* MCU Configuration--------------------------------------------------------*/
  HAL_Init();

  /* USER CODE BEGIN Init */
#ifdef DEBUG
  /* Debug 路径�?FSBL，必须自己拉 PLL1 + 配时钟树（CPUCLK=600MHz、SYSCLK=400MHz）�?
     不调的话 LTDC �?IC16 没输�?�?没像素时�?�?屏幕收不到同步信号，背光亮但无图像�?*/
  sys_clock_config_debug();
  SystemCoreClockUpdate();
#endif
  /* USER CODE END Init */

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_GPDMA1_Init();
  MX_LTDC_Init();
  MX_DMA2D_Init();
  MX_XSPI1_Init();
  MX_I2C4_Init();
  MX_TIM3_Init();
  MX_SDMMC2_SD_Init();
  MX_SPI2_Init();
  MX_SPI3_Init();
  MX_SPI4_Init();
  MX_SPI5_Init();
  MX_USART1_UART_Init();
  MX_I2C2_Init();
  MX_USART2_UART_Init();
  MX_TIM4_Init();
  SystemIsolation_Config();
  /* USER CODE BEGIN 2 */
  /* Required in both boot modes:
   * - marks HyperRAM Non-cacheable for LTDC/DMA2D coherency;
   * - marks the linker-managed .noncacheable section Non-cacheable for GPDMA.
   * FSBL does not configure the application's MPU regions. */
  sys_mpu_config();

#if FPGA_SPI_GPDMA_STARTUP_TEST
  fpga_spi_gpdma_startup_test_bus((fpga_axil_bus_id_t)FPGA_SPI_GPDMA_A_SPI_BUS,
                                  (fpga_axil_bus_id_t)FPGA_SPI_GPDMA_B_SPI_BUS);
#endif
#if FPGA_SPI_CONNECTIVITY_STARTUP_TEST
  fpga_spi_connectivity_init();
#endif
#if AD_DA_SPI_ENTRY_STARTUP_TEST
  ad_da_spi_entry_startup_test();
#endif
#if DAC8562_CLOSED_LOOP_STARTUP_TEST
  dac8562_closed_loop_startup_test_bus((fpga_axil_bus_id_t)DAC8562_TEST_SPI_BUS);
#endif
#if AD9708_FULL_STARTUP_TEST
  ad9708_full_startup_test_bus((ad9708_bus_id_t)AD9708_TEST_SPI_BUS);
#endif
#if AD9708_SCOPE_SWEEP_TEST
  ad9708_scope_sweep_test_bus((ad9708_bus_id_t)AD9708_TEST_SPI_BUS);
#endif
#if AD9288_SCOPE_STARTUP_TEST
  ad9288_scope_startup_test_bus((fpga_axil_bus_id_t)AD9288_TEST_SPI_BUS);
#endif
#if FS_SDNAND_STARTUP_TEST
  fs_sdnand_startup_test();
#endif
#if AIWB2_STARTUP_TEST
  g_aiwb2_startup_test_done = 0U;
  g_aiwb2_startup_status = AIWB2_TIMEOUT;
  g_aiwb2_at_status = AIWB2_TIMEOUT;
  g_aiwb2_gmr_status = AIWB2_TIMEOUT;
  g_aiwb2_ate0_status = AIWB2_TIMEOUT;
  g_aiwb2_cwmode_status = AIWB2_TIMEOUT;
  g_aiwb2_cwjap_status = AIWB2_TIMEOUT;
  g_aiwb2_cipmux_status = AIWB2_TIMEOUT;
  g_aiwb2_cipserver_status = AIWB2_TIMEOUT;
  g_aiwb2_cifsr_status = AIWB2_TIMEOUT;
  g_aiwb2_gmr_len = 0U;
  g_aiwb2_cifsr_len = 0U;
  memset((void *)g_aiwb2_gmr_response, 0, sizeof(g_aiwb2_gmr_response));
  memset((void *)g_aiwb2_cifsr_response, 0, sizeof(g_aiwb2_cifsr_response));

  g_aiwb2_startup_status = aiwb2_init(&huart2);
  if (g_aiwb2_startup_status == AIWB2_OK)
  {
    size_t read_len = 0U;
    char cmd[192];

    g_aiwb2_at_status = aiwb2_at_test(1000U);
    if (g_aiwb2_at_status == AIWB2_OK)
    {
      g_aiwb2_ate0_status = aiwb2_send_cmd("ATE0", 1000U);
      if (g_aiwb2_ate0_status == AIWB2_OK)
      {
        g_aiwb2_ate0_status = aiwb2_wait_for("OK", 1000U);
      }

      memset((void *)g_aiwb2_gmr_response, 0, sizeof(g_aiwb2_gmr_response));
      g_aiwb2_gmr_status = aiwb2_send_cmd("AT+GMR", 1000U);
      if (g_aiwb2_gmr_status == AIWB2_OK)
      {
        g_aiwb2_gmr_status = aiwb2_read((uint8_t *)g_aiwb2_gmr_response,
                                        sizeof(g_aiwb2_gmr_response) - 1U,
                                        &read_len,
                                        1500U);
        g_aiwb2_gmr_len = (uint32_t)read_len;
      }

      g_aiwb2_cwmode_status = aiwb2_send_cmd("AT+WMODE=1,0", 1000U);
      if (g_aiwb2_cwmode_status == AIWB2_OK)
      {
        g_aiwb2_cwmode_status = aiwb2_wait_for("OK", 2000U);
      }

      if ((g_aiwb2_cwmode_status == AIWB2_OK) &&
          (AIWB2_TCP_TEST_STA_SSID[0] != '\0') &&
          (AIWB2_TCP_TEST_STA_PASSWORD[0] != '\0'))
      {
        snprintf(cmd, sizeof(cmd), "AT+WJAP=%s,%s",
                 AIWB2_TCP_TEST_STA_SSID,
                 AIWB2_TCP_TEST_STA_PASSWORD);
        g_aiwb2_cwjap_status = aiwb2_send_cmd(cmd, 1000U);
        if (g_aiwb2_cwjap_status == AIWB2_OK)
        {
          g_aiwb2_cwjap_status = aiwb2_wait_for("OK", 30000U);
        }
      }
      else if (g_aiwb2_cwmode_status == AIWB2_OK)
      {
        g_aiwb2_cwjap_status = AIWB2_INVALID_ARG;
      }

      read_len = 0U;
      memset((void *)g_aiwb2_cifsr_response, 0, sizeof(g_aiwb2_cifsr_response));
      g_aiwb2_cifsr_status = aiwb2_send_cmd("AT+WJAP?", 1000U);
      if (g_aiwb2_cifsr_status == AIWB2_OK)
      {
        g_aiwb2_cifsr_status = aiwb2_read((uint8_t *)g_aiwb2_cifsr_response,
                                          sizeof(g_aiwb2_cifsr_response) - 1U,
                                          &read_len,
                                          1500U);
        g_aiwb2_cifsr_len = (uint32_t)read_len;
      }

      if (g_aiwb2_cwjap_status == AIWB2_OK)
      {
        g_aiwb2_cipmux_status = AIWB2_OK;
      }

      if (g_aiwb2_cipmux_status == AIWB2_OK)
      {
        g_aiwb2_cipserver_status = aiwb2_send_cmd("AT+SOCKET=3,5000", 1000U);
        if (g_aiwb2_cipserver_status == AIWB2_OK)
        {
          g_aiwb2_cipserver_status = aiwb2_wait_for("OK", 1000U);
        }
      }
    }
  }
  else
  {
    g_aiwb2_at_status = g_aiwb2_startup_status;
    g_aiwb2_gmr_status = g_aiwb2_startup_status;
  }
  g_aiwb2_startup_test_done = 1U;
#endif

  /* Kick off touch IC reset pulse NOW so the 100ms settle window overlaps
   * with rgblcd_init / lv_init / lv_port_disp_init below; tp_init() (called
   * from lv_port_indev_init) blocks on tp_reset_pulse_wait() if the window
   * hasn't elapsed by then. */
  tp_reset_pulse_begin();

  HAL_GPIO_WritePin(GPIOG, GPIO_PIN_10, GPIO_PIN_SET);

  /* HyperRAM (XSPI1) memory-mapped enable.
   *
   * MX_XSPI1_Init() above only configures the controller (HyperBus mode, IOPort,
   * tRWR/tACC). The HyperRAM chip itself is still in single-ended-clock reset
   * defaults, and the controller is in indirect mode �?accessing 0x90000000
   * (where .EXTRAM and the LTDC framebuffer live) won't reach the device.
   *
   * Debug only: FSBL has already done this in Release. Re-running it on the
   * live interface would wedge the chip (same reason MX_XSPI1_Init is skipped
   * in Release �?see #define above).
   */
#ifdef DEBUG
  HyperRAM_ObjectTypeDef hyperram_obj;
  if (HyperRAM_Init(&hyperram_obj, &hxspi1) != HyperRAM_OK)
  {
    Error_Handler();
  }
  if (HyperRAM_EnableMemoryMappedMode(&hyperram_obj) != HyperRAM_OK)
  {
    Error_Handler();
  }

  /* Zero-initialize the entire .EXTRAM region in HyperRAM.
   * TLSF allocator and other data structures assume clean memory;
   * random data in HyperRAM causes corruption and HardFaults.
   * Use linker symbols to get the actual region bounds. */
  extern uint8_t _sextram[], _eextram[];
  memset(_sextram, 0, (size_t)(_eextram - _sextram));
#endif

  rgblcd_init();  /* 初始化RGB LCD（内部已清屏为白色） */
  /* Note: Don't call rgblcd_clear() here - LVGL will manage the framebuffer */

  /* LVGL bring-up. Order matters:
   *   - rgblcd_init() above set up LTDC scanning the framebuffer at
   *     g_ltdc_lcd_framebuf; lv_port_disp.c renders into a small partial
   *     buffer in internal RAM and DMA2D-blits it into g_ltdc_lcd_framebuf.
   *   - lv_init() must run before any other LVGL API.
   *   - HAL_TIM_Base_Start_IT(&htim3) starts the 1 kHz tick IRQ; the TIM3
   *     period-elapsed callback in stm32n6xx_it.c calls lv_tick_inc(1).
   *   - lv_port_indev_init() inits Alientek touch (tp_init) and registers
   *     a pointer-type input device.
   * After this block, the main loop pumps lv_timer_handler(). */
  lv_init();
  HAL_TIM_Base_Start_IT(&htim3);
  lv_port_disp_init();
  lv_port_indev_init();

  /* Initialize User_UI �?ui_kernel_init() creates the active screen, then
   * runs each registered ui_module's init() (build widgets) and event_init()
   * (bind handlers). Modules register themselves at __libc_init_array time
   * via UI_MODULE_REGISTER, so the registry is already populated here. */
  ui_kernel_init();

  /* 堆水位监�?timer —�?1s 周期,�?g_lvgl_heap_* 全局变量定义处的注释. */
  lv_timer_create(lvgl_heap_monitor_cb, 1000, NULL);

  /* Hand ui_kernel_tick off to LVGL's timer scheduler �?period 5 ms is the
   * floor for modules registered with update_period_ms=0; modules with a
   * larger period still respect their own value (the kernel checks elapsed
   * time per module). 5 ms matches the lv_timer_handler_run_in_period below
   * so the kernel tick lands once per LVGL service cycle. */
  lv_timer_create(ui_kernel_tick_lv_cb, 5, NULL);
  tx_kernel_enter();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* Service LVGL with a 5 ms period floor. lv_timer_handler_run_in_period
     * returns the time-to-next-timer; if no timer is due it returns quickly
     * without rerunning render / indev / kernel-tick logic. Replacing the
     * raw lv_timer_handler() (which had no throttle) was the key fix for
     * touch-response latency �?the bare-call variant pinned the CPU at
     * 100% spinning through indev reads and dirty-rect checks, so user
     * input dispatch sat behind a queue of redundant work each cycle.
     *
     * ui_kernel_tick is dispatched as a 5 ms LVGL timer (see lv_timer_create
     * above), so don't double-invoke from this loop. */
    //lv_timer_handler_run_in_period(5);

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief Peripherals Common Clock Configuration
  * @retval None
  */
void PeriphCommonClock_Config(void)
{
  RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};

  /** Initializes the peripherals clock
  */
  PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_TIM|RCC_PERIPHCLK_CKPER;
  PeriphClkInitStruct.CkperClockSelection = RCC_CLKPCLKSOURCE_HSI;
  PeriphClkInitStruct.TIMPresSelection = RCC_TIMPRES_DIV1;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief RIF Initialization Function
  * @param None
  * @retval None
  */
  static void SystemIsolation_Config(void)
{

/* USER CODE BEGIN RIF_Init 0 */

/* USER CODE END RIF_Init 0 */

  /* set all required IPs as secure privileged */
  __HAL_RCC_RIFSC_CLK_ENABLE();

  /*RIMC configuration*/
  RIMC_MasterConfig_t RIMC_master = {0};
  RIMC_master.MasterCID = RIF_CID_1;
  RIMC_master.SecPriv = RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV;
  HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_DMA2D, &RIMC_master);

  HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_LTDC1, &RIMC_master);

  RIMC_master.SecPriv = RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_NPRIV;
  HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_SDMMC2, &RIMC_master);

  /*RISUP configuration*/
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_DMA2D , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_LTDCL1 , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);

  /* RIF-Aware IPs Config */

  /* set up PWR configuration */
  HAL_PWR_ConfigAttributes(PWR_ITEM_0,PWR_SEC_NPRIV);
  HAL_PWR_ConfigAttributes(PWR_ITEM_WKUP1,PWR_SEC_NPRIV);

  /* set up GPDMA configuration */
  /* set GPDMA1 channel 0 used by SPI2 */
  if (HAL_DMA_ConfigChannelAttributes(&handle_GPDMA1_Channel0,DMA_CHANNEL_SEC|DMA_CHANNEL_PRIV|DMA_CHANNEL_SRC_SEC|DMA_CHANNEL_DEST_SEC)!= HAL_OK )
  {
    Error_Handler();
  }
  /* set GPDMA1 channel 1 used by SPI2 */
  if (HAL_DMA_ConfigChannelAttributes(&handle_GPDMA1_Channel1,DMA_CHANNEL_SEC|DMA_CHANNEL_PRIV|DMA_CHANNEL_SRC_SEC|DMA_CHANNEL_DEST_SEC)!= HAL_OK )
  {
    Error_Handler();
  }
  /* set GPDMA1 channel 2 used by SPI3 */
  if (HAL_DMA_ConfigChannelAttributes(&handle_GPDMA1_Channel2,DMA_CHANNEL_SEC|DMA_CHANNEL_PRIV|DMA_CHANNEL_SRC_SEC|DMA_CHANNEL_DEST_SEC)!= HAL_OK )
  {
    Error_Handler();
  }
  /* set GPDMA1 channel 3 used by SPI3 */
  if (HAL_DMA_ConfigChannelAttributes(&handle_GPDMA1_Channel3,DMA_CHANNEL_SEC|DMA_CHANNEL_PRIV|DMA_CHANNEL_SRC_SEC|DMA_CHANNEL_DEST_SEC)!= HAL_OK )
  {
    Error_Handler();
  }
  /* set GPDMA1 channel 4 used by SPI4 */
  if (HAL_DMA_ConfigChannelAttributes(&handle_GPDMA1_Channel4,DMA_CHANNEL_SEC|DMA_CHANNEL_PRIV|DMA_CHANNEL_SRC_SEC|DMA_CHANNEL_DEST_SEC)!= HAL_OK )
  {
    Error_Handler();
  }
  /* set GPDMA1 channel 5 used by SPI4 */
  if (HAL_DMA_ConfigChannelAttributes(&handle_GPDMA1_Channel5,DMA_CHANNEL_SEC|DMA_CHANNEL_PRIV|DMA_CHANNEL_SRC_SEC|DMA_CHANNEL_DEST_SEC)!= HAL_OK )
  {
    Error_Handler();
  }
  /* set GPDMA1 channel 6 used by SPI5 */
  if (HAL_DMA_ConfigChannelAttributes(&handle_GPDMA1_Channel6,DMA_CHANNEL_SEC|DMA_CHANNEL_PRIV|DMA_CHANNEL_SRC_SEC|DMA_CHANNEL_DEST_SEC)!= HAL_OK )
  {
    Error_Handler();
  }
  /* set GPDMA1 channel 7 used by SPI5 */
  if (HAL_DMA_ConfigChannelAttributes(&handle_GPDMA1_Channel7,DMA_CHANNEL_SEC|DMA_CHANNEL_PRIV|DMA_CHANNEL_SRC_SEC|DMA_CHANNEL_DEST_SEC)!= HAL_OK )
  {
    Error_Handler();
  }
  /* set GPDMA1 channel 8 used by USART2 */
  if (HAL_DMA_ConfigChannelAttributes(&handle_GPDMA1_Channel8,DMA_CHANNEL_SEC|DMA_CHANNEL_PRIV|DMA_CHANNEL_SRC_SEC|DMA_CHANNEL_DEST_SEC)!= HAL_OK )
  {
    Error_Handler();
  }

  /* set up GPIO configuration */
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_0,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_1,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_2,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_3,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_5,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_8,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_9,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_10,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_11,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOB,GPIO_PIN_6,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOB,GPIO_PIN_7,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOB,GPIO_PIN_10,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOB,GPIO_PIN_11,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOB,GPIO_PIN_12,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOB,GPIO_PIN_15,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOC,GPIO_PIN_0,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOC,GPIO_PIN_1,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOC,GPIO_PIN_2,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOC,GPIO_PIN_3,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOC,GPIO_PIN_4,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOC,GPIO_PIN_5,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOC,GPIO_PIN_6,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOC,GPIO_PIN_10,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOC,GPIO_PIN_11,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOC,GPIO_PIN_12,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOC,GPIO_PIN_13,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOD,GPIO_PIN_1,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOD,GPIO_PIN_2,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOD,GPIO_PIN_3,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOD,GPIO_PIN_4,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOD,GPIO_PIN_6,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOD,GPIO_PIN_7,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOD,GPIO_PIN_14,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOD,GPIO_PIN_15,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOE,GPIO_PIN_4,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOE,GPIO_PIN_5,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOE,GPIO_PIN_6,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOE,GPIO_PIN_10,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOE,GPIO_PIN_11,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOE,GPIO_PIN_12,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOE,GPIO_PIN_13,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOE,GPIO_PIN_14,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOE,GPIO_PIN_15,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOF,GPIO_PIN_2,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOF,GPIO_PIN_3,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOF,GPIO_PIN_4,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOF,GPIO_PIN_6,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOF,GPIO_PIN_8,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOF,GPIO_PIN_9,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOG,GPIO_PIN_0,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOG,GPIO_PIN_3,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOG,GPIO_PIN_5,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOG,GPIO_PIN_9,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOG,GPIO_PIN_10,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOG,GPIO_PIN_11,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOG,GPIO_PIN_13,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOH,GPIO_PIN_4,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOH,GPIO_PIN_6,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOH,GPIO_PIN_7,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOH,GPIO_PIN_8,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOO,GPIO_PIN_0,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOO,GPIO_PIN_2,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOO,GPIO_PIN_4,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOO,GPIO_PIN_5,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_0,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_1,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_2,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_3,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_4,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_5,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_6,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_7,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_9,GPIO_PIN_SEC|GPIO_PIN_NPRIV);

/* USER CODE BEGIN RIF_Init 1 */
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_I2C2,
                                        RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_NPRIV);

/* USER CODE END RIF_Init 1 */
/* USER CODE BEGIN RIF_Init 2 */

/* USER CODE END RIF_Init 2 */

}

/* USER CODE BEGIN 4 */

/* LVGL assertion failure hook �?wired via LV_ASSERT_HANDLER in lv_conf.h.
 *
 * On failure: trigger a software breakpoint so the debugger stops here. From
 * the backtrace you'll see which LV_ASSERT macro fired and on which object.
 * If no debugger is attached, BKPT escalates to HardFault and we fall into
 * the while(1) below �?same end state as the default `while(1);` handler. */
void lv_assert_failed(void)
{
    __asm volatile("bkpt #0");
    while (1) { }
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
