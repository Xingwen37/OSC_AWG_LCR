#include "app_threadx.h"

#include "led.h"
#include "fpga_spi_loopback.h"
#include "bridge/ui_fpga_backend.h"
#include "lvgl.h"
#include "esp8266_tcp_control_demo.h"
#include "esp8266_lua_service.h"
#include "lua_service.h"
#include "usart.h"

#define GUI_THREAD_STACK_SIZE   (16 * 1024)
#define GUI_THREAD_PRIORITY     5
#define TEST_THREAD_STACK_SIZE  2048
#define FPGA_BACKEND_THREAD_STACK_SIZE 4096
#define WIFI_DEMO_THREAD_STACK_SIZE 4096
#define WIFI_LUA_THREAD_STACK_SIZE  (6 * 1024)
#ifndef FPGA_SPI_LOOPBACK_IN_GUI_THREAD
#define FPGA_SPI_LOOPBACK_IN_GUI_THREAD 0
#endif
#ifndef ESP8266_TCP_CONTROL_DEMO
#define ESP8266_TCP_CONTROL_DEMO 0
#endif
#ifndef ESP8266_LUA_SERVICE
#define ESP8266_LUA_SERVICE 0
#endif
#define LED0_THREAD_PRIORITY    10
#define LED1_THREAD_PRIORITY    11
#define FPGA_BACKEND_THREAD_PRIORITY 8
#define WORKER_THREAD_PRIORITY  12
#define MONITOR_THREAD_PRIORITY 13
#define WIFI_DEMO_THREAD_PRIORITY 14

static TX_THREAD gui_thread;
static TX_THREAD led0_thread;
static TX_THREAD led1_thread;
static TX_THREAD fpga_backend_thread;
static TX_THREAD worker_thread;
static TX_THREAD monitor_thread;
#if ESP8266_TCP_CONTROL_DEMO
static TX_THREAD wifi_demo_thread;
#endif
#if ESP8266_LUA_SERVICE
static TX_THREAD wifi_lua_thread;
static ULONG wifi_lua_thread_stack[WIFI_LUA_THREAD_STACK_SIZE / sizeof(ULONG)];
#endif

static VOID gui_thread_entry(ULONG id);
static VOID led0_thread_entry(ULONG id);
static VOID led1_thread_entry(ULONG id);
static VOID worker_thread_entry(ULONG id);
static VOID monitor_thread_entry(ULONG id);
#if ESP8266_TCP_CONTROL_DEMO
static VOID wifi_demo_thread_entry(ULONG id);
#endif
#if ESP8266_LUA_SERVICE
static VOID wifi_lua_thread_entry(ULONG id);
#endif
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
#if ESP8266_TCP_CONTROL_DEMO
volatile ULONG g_threadx_wifi_demo_ticks;
#endif
#if ESP8266_LUA_SERVICE
volatile ULONG g_threadx_wifi_lua_ticks;
#endif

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

    status = create_thread_from_pool(byte_pool, &fpga_backend_thread, "FPGA UI Backend",
                                     ui_fpga_backend_thread_entry, 0,
                                     FPGA_BACKEND_THREAD_STACK_SIZE,
                                     FPGA_BACKEND_THREAD_PRIORITY);
    if (status != TX_SUCCESS) return status;

    status = create_thread_from_pool(byte_pool, &worker_thread, "Worker Thread",
                                     worker_thread_entry, 0,
                                     TEST_THREAD_STACK_SIZE, WORKER_THREAD_PRIORITY);
    if (status != TX_SUCCESS) return status;

    status = create_thread_from_pool(byte_pool, &monitor_thread, "Monitor Thread",
                                     monitor_thread_entry, 0,
                                     TEST_THREAD_STACK_SIZE, MONITOR_THREAD_PRIORITY);
    if (status != TX_SUCCESS) return status;

    status = lua_service_start();
    if (status != TX_SUCCESS) return status;
#if ESP8266_TCP_CONTROL_DEMO
    status = create_thread_from_pool(byte_pool, &wifi_demo_thread, "WiFi Demo Thread",
                                     wifi_demo_thread_entry, 0,
                                     WIFI_DEMO_THREAD_STACK_SIZE, WIFI_DEMO_THREAD_PRIORITY);
    if (status != TX_SUCCESS) return status;
#endif
#if ESP8266_LUA_SERVICE
    status = tx_thread_create(&wifi_lua_thread,
                              "WiFi Lua Thread",
                              wifi_lua_thread_entry,
                              0,
                              wifi_lua_thread_stack,
                              sizeof(wifi_lua_thread_stack),
                              WIFI_DEMO_THREAD_PRIORITY,
                              WIFI_DEMO_THREAD_PRIORITY,
                              TX_NO_TIME_SLICE,
                              TX_AUTO_START);
    if (status != TX_SUCCESS) return status;
#endif

    return TX_SUCCESS;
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

    while (1)
    {
        g_threadx_worker_ticks++;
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

#if ESP8266_TCP_CONTROL_DEMO
static VOID wifi_demo_thread_entry(ULONG id)
{
    TX_PARAMETER_NOT_USED(id);

    g_threadx_wifi_demo_ticks++;
    esp8266_tcp_control_demo_run(&huart2);

    while (1)
    {
        g_threadx_wifi_demo_ticks++;
        tx_thread_sleep(100);
    }
}
#endif

#if ESP8266_LUA_SERVICE
static VOID wifi_lua_thread_entry(ULONG id)
{
    TX_PARAMETER_NOT_USED(id);

    g_threadx_wifi_lua_ticks++;
    esp8266_lua_service_run(&huart2);

    while (1)
    {
        g_threadx_wifi_lua_ticks++;
        tx_thread_sleep(100);
    }
}
#endif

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
