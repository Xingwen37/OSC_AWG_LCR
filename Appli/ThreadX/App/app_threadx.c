#include "app_threadx.h"

#include "led.h"
#include "fpga_spi_loopback.h"
#include "i2c.h"
#include "lvgl.h"
#include "si5351.h"

#define GUI_THREAD_STACK_SIZE   (16 * 1024)
#define GUI_THREAD_PRIORITY     5
#define TEST_THREAD_STACK_SIZE  2048
#ifndef FPGA_SPI_LOOPBACK_IN_GUI_THREAD
#define FPGA_SPI_LOOPBACK_IN_GUI_THREAD 0
#endif
#ifndef SI5351_ENABLE_FPGA_CLK_TEST
/* SI5351 and capacitive touch currently share PD14/PD4. Keep the SI5351
 * startup probe disabled by default so the worker thread does not reconfigure
 * those pins away from the touch controller during GUI bring-up. */
#define SI5351_ENABLE_FPGA_CLK_TEST 0
#endif
#define SI5351_TEST_CLK0_FREQ_HZ    50000000UL
#define SI5351_TEST_CLK1_FREQ_HZ    50000000UL
#define SI5351_TEST_CLK2_FREQ_HZ    50000000UL
#define LED0_THREAD_PRIORITY    10
#define LED1_THREAD_PRIORITY    11
#define WORKER_THREAD_PRIORITY  12
#define MONITOR_THREAD_PRIORITY 13

static TX_THREAD gui_thread;
static TX_THREAD led0_thread;
static TX_THREAD led1_thread;
static TX_THREAD worker_thread;
static TX_THREAD monitor_thread;

static VOID gui_thread_entry(ULONG id);
static VOID led0_thread_entry(ULONG id);
static VOID led1_thread_entry(ULONG id);
static VOID worker_thread_entry(ULONG id);
static VOID monitor_thread_entry(ULONG id);
static UINT create_thread_from_pool(TX_BYTE_POOL *byte_pool,
                                    TX_THREAD *thread,
                                    CHAR *name,
                                    VOID (*entry)(ULONG),
                                    ULONG input,
                                    ULONG stack_size,
                                    UINT priority);

volatile ULONG g_threadx_gui_ticks;
volatile ULONG g_threadx_led0_ticks;
volatile ULONG g_threadx_led1_ticks;
volatile ULONG g_threadx_worker_ticks;
volatile ULONG g_threadx_monitor_ticks;
volatile ULONG g_threadx_monitor_gui_snapshot;
volatile ULONG g_threadx_monitor_worker_snapshot;
volatile ULONG g_si5351_probe_ticks;
volatile uint32_t g_si5351_probe_check_status;
volatile uint32_t g_si5351_probe_read_status;
volatile uint32_t g_si5351_probe_status_reg;
volatile uint32_t g_si5351_probe_ready;
volatile uint32_t g_si5351_probe_revid;
volatile uint32_t g_si5351_probe_hal_error;
volatile uint32_t g_si5351_probe_i2c_state;
volatile uint32_t g_si5351_probe_i2c_mode;
volatile uint32_t g_si5351_test_init_status;
volatile uint32_t g_si5351_test_set_freq_status;
volatile uint32_t g_si5351_test_frequency_hz;
volatile uint32_t g_si5351_test_oe_ctrl;
volatile uint32_t g_si5351_test_clk_ctrl_regs;
volatile uint32_t g_si5351_test_plla_regs[2];
volatile uint32_t g_si5351_test_ms_regs[6];
volatile uint32_t g_i2c2_scan_ticks;
volatile uint32_t g_i2c2_scan_found_count;
volatile uint32_t g_i2c2_scan_first_addr;
volatile uint32_t g_i2c2_scan_si5351_found;
volatile uint32_t g_i2c2_scan_last_error;
volatile uint32_t g_si5351_bb_ticks;
volatile uint32_t g_si5351_bb_ack;
volatile uint32_t g_si5351_bb_sda_after_ack;
volatile uint32_t g_si5351_bb_read_status;
volatile uint32_t g_si5351_bb_status_reg;
volatile uint32_t g_si5351_bb_status_ready;
volatile uint32_t g_i2c2_probe_isr;
volatile uint32_t g_i2c2_probe_cr1;
volatile uint32_t g_i2c2_probe_cr2;
volatile uint32_t g_i2c2_probe_timingr;
volatile uint32_t g_i2c2_probe_isr_after_init;
volatile uint32_t g_i2c2_probe_isr_after_check;
volatile uint32_t g_i2c2_probe_error_after_check;

UINT app_threadx_init(VOID *memory_ptr)
{
    TX_BYTE_POOL *byte_pool = (TX_BYTE_POOL *)memory_ptr;
    UINT status;

    status = create_thread_from_pool(byte_pool, &gui_thread, "GUI Thread",
                                     gui_thread_entry, 0,
                                     GUI_THREAD_STACK_SIZE, GUI_THREAD_PRIORITY);
    if (status != TX_SUCCESS) return status;

    status = create_thread_from_pool(byte_pool, &led0_thread, "LED0 Thread",
                                     led0_thread_entry, 0,
                                     TEST_THREAD_STACK_SIZE, LED0_THREAD_PRIORITY);
    if (status != TX_SUCCESS) return status;

    status = create_thread_from_pool(byte_pool, &led1_thread, "LED1 Thread",
                                     led1_thread_entry, 0,
                                     TEST_THREAD_STACK_SIZE, LED1_THREAD_PRIORITY);
    if (status != TX_SUCCESS) return status;

    status = create_thread_from_pool(byte_pool, &worker_thread, "Worker Thread",
                                     worker_thread_entry, 0,
                                     TEST_THREAD_STACK_SIZE, WORKER_THREAD_PRIORITY);
    if (status != TX_SUCCESS) return status;

    return create_thread_from_pool(byte_pool, &monitor_thread, "Monitor Thread",
                                   monitor_thread_entry, 0,
                                   TEST_THREAD_STACK_SIZE, MONITOR_THREAD_PRIORITY);
}

static VOID gui_thread_entry(ULONG id)
{
    TX_PARAMETER_NOT_USED(id);
#if FPGA_SPI_LOOPBACK_IN_GUI_THREAD
    fpga_spi_loopback_init();
#endif

    while (1)
    {
        g_threadx_gui_ticks++;
#if FPGA_SPI_LOOPBACK_IN_GUI_THREAD
        fpga_spi_loopback_selftest();
#endif
        lv_timer_handler_run_in_period(5);
        tx_thread_sleep(1);
    }
}

static VOID led0_thread_entry(ULONG id)
{
    TX_PARAMETER_NOT_USED(id);

    while (1)
    {
        g_threadx_led0_ticks++;
        LED0_TOGGLE();
        tx_thread_sleep(25);
    }
}

static VOID led1_thread_entry(ULONG id)
{
    TX_PARAMETER_NOT_USED(id);

    while (1)
    {
        g_threadx_led1_ticks++;
        LED1_TOGGLE();
        tx_thread_sleep(50);
    }
}

static VOID worker_thread_entry(ULONG id)
{
    TX_PARAMETER_NOT_USED(id);

#if SI5351_ENABLE_FPGA_CLK_TEST
    tx_thread_sleep(10);
    HAL_I2C_DeInit(&hi2c2);
    __HAL_RCC_I2C2_FORCE_RESET();
    __HAL_RCC_I2C2_RELEASE_RESET();
    MX_I2C2_Init();
    g_i2c2_probe_isr_after_init = I2C2->ISR;

    tx_thread_sleep(10);
    g_si5351_probe_check_status = (uint32_t)si5351_check();
    if (g_si5351_probe_check_status == SI5351_OK)
    {
        g_si5351_test_init_status = (uint32_t)si5351_init();
        if (g_si5351_test_init_status == SI5351_OK)
        {
#if SI5351_ENABLE_FPGA_CLK_TEST
            g_si5351_test_set_freq_status =
                (uint32_t)si5351_configure_outputs((const si5351_output_config_t[]) {
                                                       {
                                                           .clk = SI5351_CLK0,
                                                           .freq_hz = SI5351_TEST_CLK0_FREQ_HZ,
                                                           .drive = SI5351_DRIVE_8MA,
                                                           .enabled = 1U,
                                                       },
                                                       {
                                                           .clk = SI5351_CLK1,
                                                           .freq_hz = SI5351_TEST_CLK1_FREQ_HZ,
                                                           .drive = SI5351_DRIVE_8MA,
                                                           .enabled = 1U,
                                                       },
                                                       {
                                                           .clk = SI5351_CLK2,
                                                           .freq_hz = SI5351_TEST_CLK2_FREQ_HZ,
                                                           .drive = SI5351_DRIVE_8MA,
                                                           .enabled = 1U,
                                                       },
                                                   },
                                                   3U);
            if (g_si5351_test_set_freq_status == SI5351_OK)
            {
                uint8_t reg;
                uint8_t value;

                g_si5351_test_frequency_hz = SI5351_TEST_CLK0_FREQ_HZ;
                if (si5351_read_register(3U, &value) == SI5351_OK)
                {
                    g_si5351_test_oe_ctrl = value;
                }
                if (si5351_read_register(9U, &value) == SI5351_OK)
                {
                    g_si5351_test_oe_ctrl |= (uint32_t)value << 8;
                }
                if (si5351_read_register(15U, &value) == SI5351_OK)
                {
                    g_si5351_test_oe_ctrl |= (uint32_t)value << 16;
                }
                if (si5351_read_register(24U, &value) == SI5351_OK)
                {
                    g_si5351_test_oe_ctrl |= (uint32_t)value << 24;
                }
                g_si5351_test_clk_ctrl_regs = 0U;
                for (reg = 0U; reg < 3U; reg++)
                {
                    if (si5351_read_register((uint8_t)(16U + reg), &value) == SI5351_OK)
                    {
                        g_si5351_test_clk_ctrl_regs |= (uint32_t)value << (reg * 8U);
                    }
                }
                for (reg = 0U; reg < 6U; reg++)
                {
                    g_si5351_test_ms_regs[reg] = 0U;
                }
                for (reg = 0U; reg < 8U; reg++)
                {
                    if (si5351_read_register((uint8_t)(26U + reg), &value) == SI5351_OK)
                    {
                        g_si5351_test_plla_regs[reg / 4U] |=
                            (uint32_t)value << ((reg % 4U) * 8U);
                    }
                    if (si5351_read_register((uint8_t)(42U + reg), &value) == SI5351_OK)
                    {
                        g_si5351_test_ms_regs[reg / 4U] |=
                            (uint32_t)value << ((reg % 4U) * 8U);
                    }
                    if (si5351_read_register((uint8_t)(50U + reg), &value) == SI5351_OK)
                    {
                        g_si5351_test_ms_regs[2U + (reg / 4U)] |=
                            (uint32_t)value << ((reg % 4U) * 8U);
                    }
                    if (si5351_read_register((uint8_t)(58U + reg), &value) == SI5351_OK)
                    {
                        g_si5351_test_ms_regs[4U + (reg / 4U)] |=
                            (uint32_t)value << ((reg % 4U) * 8U);
                    }
                }
            }
#else
            g_si5351_test_set_freq_status = SI5351_OK;
            g_si5351_test_frequency_hz = 0U;
#endif
        }
    }

    while (1)
    {
        uint8_t status = 0U;

        g_threadx_worker_ticks++;
        g_si5351_probe_check_status = (uint32_t)si5351_check();
        g_i2c2_probe_isr_after_check = I2C2->ISR;
        g_i2c2_probe_error_after_check = HAL_I2C_GetError(&hi2c2);
        g_si5351_probe_read_status = (uint32_t)si5351_read_status(&status);
        g_si5351_probe_status_reg = status;
        g_si5351_probe_ready = (g_si5351_probe_read_status == SI5351_OK)
                                   ? si5351_status_ready(status)
                                   : 0U;
        g_si5351_probe_revid = status & SI5351_STATUS_REVID_MASK;
        g_si5351_probe_hal_error = HAL_I2C_GetError(&hi2c2);
        g_si5351_probe_i2c_state = (uint32_t)HAL_I2C_GetState(&hi2c2);
        g_si5351_probe_i2c_mode = (uint32_t)HAL_I2C_GetMode(&hi2c2);
        g_i2c2_probe_isr = I2C2->ISR;
        g_i2c2_probe_cr1 = I2C2->CR1;
        g_i2c2_probe_cr2 = I2C2->CR2;
        g_i2c2_probe_timingr = I2C2->TIMINGR;
        g_si5351_probe_ticks++;

        g_si5351_bb_ack = 0U;
        g_si5351_bb_read_status = 0U;
        g_si5351_bb_status_reg = 0U;
        g_si5351_bb_status_ready = 0U;
        g_si5351_bb_sda_after_ack = 0U;
        g_i2c2_scan_si5351_found = (g_si5351_probe_check_status == SI5351_OK) ? 1U : 0U;
        g_i2c2_scan_found_count = g_i2c2_scan_si5351_found;
        g_i2c2_scan_ticks = g_si5351_probe_ticks;
        g_i2c2_scan_last_error = g_si5351_probe_hal_error;
        tx_thread_sleep(200);
    }
#else
    while (1)
    {
        g_threadx_worker_ticks++;
        tx_thread_sleep(200);
    }
#endif
}

static VOID monitor_thread_entry(ULONG id)
{
    TX_PARAMETER_NOT_USED(id);

    while (1)
    {
        g_threadx_monitor_ticks++;
        g_threadx_monitor_gui_snapshot = g_threadx_gui_ticks;
        g_threadx_monitor_worker_snapshot = g_threadx_worker_ticks;
        tx_thread_sleep(100);
    }
}

static UINT create_thread_from_pool(TX_BYTE_POOL *byte_pool,
                                    TX_THREAD *thread,
                                    CHAR *name,
                                    VOID (*entry)(ULONG),
                                    ULONG input,
                                    ULONG stack_size,
                                    UINT priority)
{
    CHAR *stack_ptr;

    if (tx_byte_allocate(byte_pool, (VOID **)&stack_ptr, stack_size, TX_NO_WAIT) != TX_SUCCESS)
    {
        return TX_POOL_ERROR;
    }

    if (tx_thread_create(thread,
                         name,
                         entry,
                         input,
                         stack_ptr,
                         stack_size,
                         priority,
                         priority,
                         TX_NO_TIME_SLICE,
                         TX_AUTO_START) != TX_SUCCESS)
    {
        return TX_THREAD_ERROR;
    }

    return TX_SUCCESS;
}
