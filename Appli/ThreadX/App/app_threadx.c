#include "app_threadx.h"

#include "led.h"
#include "fpga_spi_loopback.h"
#include "i2c.h"
#include "lvgl.h"
#include "si5351.h"

#define GUI_THREAD_STACK_SIZE   (16 * 1024)
#define GUI_THREAD_PRIORITY     5
#define TEST_THREAD_STACK_SIZE  512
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

    while (1)
    {
        g_threadx_gui_ticks++;
        fpga_spi_loopback_selftest();
        lv_timer_handler();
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
    si5351_bb_init();

    while (1)
    {
        uint8_t status = 0U;

        g_threadx_worker_ticks++;
        g_si5351_bb_ack = (si5351_bb_check() == SI5351_OK) ? 1U : 0U;
        g_si5351_bb_read_status = (uint32_t)si5351_bb_read_register(0U, &status);
        g_si5351_bb_status_reg = status;
        g_si5351_bb_status_ready = (g_si5351_bb_read_status == SI5351_OK)
                                       ? si5351_status_ready(status)
                                       : 0U;
        g_si5351_bb_sda_after_ack = 0U;
        g_si5351_bb_ticks++;
        g_i2c2_scan_si5351_found = g_si5351_bb_ack;
        g_i2c2_scan_found_count = g_si5351_bb_ack;
        g_i2c2_scan_ticks = g_si5351_bb_ticks;
        tx_thread_sleep(200);
    }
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
