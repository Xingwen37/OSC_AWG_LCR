/**
 ****************************************************************************************************
 * @file        sys.c
 * @author      正点原子团队(ALIENTEK)
 * @version     V1.0
 * @date        2025-01-13
 * @brief       SYS驱动代码
 * @license     Copyright (c) 2020-2032, 广州市星翼电子科技有限公司
 ****************************************************************************************************
 * @attention
 * 
 * 实验平台:正点原子 N647开发板
 * 在线视频:www.yuanzige.com
 * 技术论坛:www.openedv.com
 * 公司网址:www.alientek.com
 * 购买地址:openedv.taobao.com
 * 
 ****************************************************************************************************
 */

#include "sys.h"

/**
 * @brief   配置系统时钟
 * @param   无
 * @retval  无
 */
void sys_clock_config_debug(void)
{
    RCC_OscInitTypeDef rcc_osc_init_struct = {0};
    RCC_ClkInitTypeDef rcc_clk_init_struct = {0};

    HAL_PWREx_ConfigSupply(PWR_SMPS_SUPPLY);

    rcc_osc_init_struct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    rcc_osc_init_struct.HSIState = RCC_HSI_ON;
    rcc_osc_init_struct.HSIDiv = RCC_HSI_DIV1;
    rcc_osc_init_struct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    rcc_osc_init_struct.PLL1.PLLState = RCC_PLL_NONE;
    rcc_osc_init_struct.PLL2.PLLState = RCC_PLL_NONE;
    rcc_osc_init_struct.PLL3.PLLState = RCC_PLL_NONE;
    rcc_osc_init_struct.PLL4.PLLState = RCC_PLL_NONE;
    HAL_RCC_OscConfig(&rcc_osc_init_struct);

    HAL_RCC_GetClockConfig(&rcc_clk_init_struct);
    if ((rcc_clk_init_struct.CPUCLKSource == RCC_CPUCLKSOURCE_IC1) || (rcc_clk_init_struct.SYSCLKSource == RCC_SYSCLKSOURCE_IC2_IC6_IC11))
    {
        rcc_clk_init_struct.ClockType = RCC_CLOCKTYPE_CPUCLK | RCC_CLOCKTYPE_SYSCLK;
        rcc_clk_init_struct.CPUCLKSource = RCC_CPUCLKSOURCE_HSI;
        rcc_clk_init_struct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
        HAL_RCC_ClockConfig(&rcc_clk_init_struct);
    }

    rcc_osc_init_struct.OscillatorType = RCC_OSCILLATORTYPE_NONE;
    rcc_osc_init_struct.PLL1.PLLState = RCC_PLL_ON;
    rcc_osc_init_struct.PLL1.PLLSource = RCC_PLLSOURCE_HSI;
    rcc_osc_init_struct.PLL1.PLLM = 4;
    rcc_osc_init_struct.PLL1.PLLN = 75;
    rcc_osc_init_struct.PLL1.PLLFractional = 0;
    rcc_osc_init_struct.PLL1.PLLP1 = 1;
    rcc_osc_init_struct.PLL1.PLLP2 = 1;
    rcc_osc_init_struct.PLL2.PLLState = RCC_PLL_NONE;
    rcc_osc_init_struct.PLL3.PLLState = RCC_PLL_NONE;
    rcc_osc_init_struct.PLL4.PLLState = RCC_PLL_NONE;
    HAL_RCC_OscConfig(&rcc_osc_init_struct);

    rcc_clk_init_struct.ClockType = RCC_CLOCKTYPE_CPUCLK | RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2 | RCC_CLOCKTYPE_PCLK5 | RCC_CLOCKTYPE_PCLK4;
    rcc_clk_init_struct.CPUCLKSource = RCC_CPUCLKSOURCE_IC1;
    rcc_clk_init_struct.SYSCLKSource = RCC_SYSCLKSOURCE_IC2_IC6_IC11;
    rcc_clk_init_struct.AHBCLKDivider = RCC_HCLK_DIV2;
    rcc_clk_init_struct.APB1CLKDivider = RCC_APB1_DIV1;
    rcc_clk_init_struct.APB2CLKDivider = RCC_APB2_DIV1;
    rcc_clk_init_struct.APB4CLKDivider = RCC_APB4_DIV1;
    rcc_clk_init_struct.APB5CLKDivider = RCC_APB5_DIV1;
    rcc_clk_init_struct.IC1Selection.ClockSelection = RCC_ICCLKSOURCE_PLL1;
    rcc_clk_init_struct.IC1Selection.ClockDivider = 2;
    rcc_clk_init_struct.IC2Selection.ClockSelection = RCC_ICCLKSOURCE_PLL1;
    rcc_clk_init_struct.IC2Selection.ClockDivider = 3;
    rcc_clk_init_struct.IC6Selection.ClockSelection = RCC_ICCLKSOURCE_PLL1;
    rcc_clk_init_struct.IC6Selection.ClockDivider = 4;
    rcc_clk_init_struct.IC11Selection.ClockSelection = RCC_ICCLKSOURCE_PLL1;
    rcc_clk_init_struct.IC11Selection.ClockDivider = 3;
    HAL_RCC_ClockConfig(&rcc_clk_init_struct);
}

/**
 * @brief   微秒级延时
 * @param   us: 延时时间
 * @retval  无
 */
void sys_delay_us(uint32_t us)
{
    uint32_t start;
    uint32_t ticks;

    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    ticks = us * (SystemCoreClock / 1000000U);
    start = DWT->CYCCNT;

    while ((uint32_t)(DWT->CYCCNT - start) < ticks)
    {
    }
}

/**
 * @brief   配置 MPU
 *
 * M55 默认 attribute map 把 0x80000000-0xDFFFFFFF（含 0x90000000 HyperRAM）
 * 标成 Normal Cacheable Write-Back。CPU 写 framebuffer 进 D-cache 不下到
 * HyperRAM，LTDC 通过 AXI 读到的是旧数据 → 屏幕白屏 / 残影。
 *
 * 这里把 0x90000000 起 32 MB 标成 Normal Non-Cacheable，覆盖 LTDC framebuffer
 * + LVGL TLSF heap 的全部 EXTRAM 内容。其他地址沿用 background map
 * （PRIVDEFENA = 1），所以代码段 / SRAM 仍保持默认 cacheable，性能不受影响。
 *
 * 注:曾尝试改成 Write-Back Cacheable + RW-Allocate 加速 CPU 访问 LVGL 堆,但
 * STM32N6 XSPI 的 memory-mapped HyperRAM region 不能正确处理 D-cache 的某些
 * 总线事务(具体表现:LVGL 第一次进 lv_timer_handler 渲染时 BusFault,BFAR
 * 指向小偏移地址,推测是 cache eviction 触发了 HyperBus 不支持的 partial-line
 * write burst 或类似事务)。保持 Non-Cacheable 是这块板子的正确选择。
 *
 * Debug 和 Release 都必须调用：FSBL 不会替应用配 MPU。
 */
void sys_mpu_config(void)
{
    MPU_Region_InitTypeDef region = {0};
    MPU_Attributes_InitTypeDef attr = {0};

    HAL_MPU_Disable();

    /* Attribute 0: Normal, Inner+Outer Non-Cacheable. */
    attr.Number     = MPU_ATTRIBUTES_NUMBER0;
    attr.Attributes = INNER_OUTER(MPU_NOT_CACHEABLE);
    HAL_MPU_ConfigMemoryAttributes(&attr);

    /* Region 0: HyperRAM 16 MiB @ 0x90000000 (链接脚本 EXTRAM LENGTH 同步).
     * 板上物理 32 MiB,但 EXTRAM 只用前 16 MiB,后 16 MiB 落 M55 默认 attr.
     * 后期扩段时同步更新 LimitAddress 与 ld 文件 LENGTH. */
    region.Enable           = MPU_REGION_ENABLE;
    region.Number           = MPU_REGION_NUMBER0;
    region.AttributesIndex  = MPU_ATTRIBUTES_NUMBER0;
    region.BaseAddress      = 0x90000000;
    region.LimitAddress     = 0x90FFFFFF;     /* inclusive, 16 MiB */
    region.AccessPermission = MPU_REGION_ALL_RW;
    region.DisableExec      = MPU_INSTRUCTION_ACCESS_DISABLE;
    region.IsShareable      = MPU_ACCESS_NOT_SHAREABLE;
    HAL_MPU_ConfigRegion(&region);

    /* Region 1: linker-managed internal SRAM DMA buffers. The linker aligns
     * both boundaries to 32 bytes, matching the Cortex-M55 cache line and
     * Armv8-M MPU region granularity. Skip the region when no object uses
     * GPDMA_BUFFER/.noncacheable. */
    if ((uint32_t)&__enoncacheable > (uint32_t)&__snoncacheable)
    {
        region.Number           = MPU_REGION_NUMBER1;
        region.BaseAddress      = (uint32_t)&__snoncacheable;
        region.LimitAddress     = (uint32_t)&__enoncacheable - 1U;
        region.AccessPermission = MPU_REGION_ALL_RW;
        region.DisableExec      = MPU_INSTRUCTION_ACCESS_DISABLE;
        region.IsShareable      = MPU_ACCESS_NOT_SHAREABLE;
        HAL_MPU_ConfigRegion(&region);
    }

    /* Enable MPU + keep background map for privileged accesses so internal
     * SRAM / Flash / peripherals stay accessible with their default attrs. */
    HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
}
