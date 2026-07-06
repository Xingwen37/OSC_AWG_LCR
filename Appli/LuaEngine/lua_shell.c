#include "lua_shell.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "lua_engine.h"
#include "lua_service.h"
#include "uart.h"
#include "usart.h"

#define LUA_SHELL_THREAD_STACK_SIZE  (2U * 1024U)
#define LUA_SHELL_THREAD_PRIORITY    16U
#define LUA_SHELL_LINE_SIZE          128U
#define LUA_SHELL_RX_RING_SIZE       256U

static TX_THREAD s_lua_shell_thread;
static ULONG s_lua_shell_stack[LUA_SHELL_THREAD_STACK_SIZE / sizeof(ULONG)];
static UINT s_lua_shell_started;
static uint8_t s_lua_shell_rx_ring[LUA_SHELL_RX_RING_SIZE];
static volatile uint32_t s_lua_shell_rx_head;
static volatile uint32_t s_lua_shell_rx_tail;

volatile uint32_t g_lua_shell_rx_count;
volatile uint32_t g_lua_shell_rx_overflow_count;
volatile uint32_t g_lua_shell_line_count;
volatile char g_lua_shell_last_line[LUA_SHELL_LINE_SIZE];

static void shell_write(const char *text)
{
    if (text == NULL) {
        return;
    }

    size_t len = strlen(text);
    while (len > 0U) {
        uint16_t chunk = (len > 0xFFFFU) ? 0xFFFFU : (uint16_t)len;
        (void)HAL_UART_Transmit(&huart1, (uint8_t *)text, chunk, 0xFFFFU);
        text += chunk;
        len -= chunk;
    }
}

static void shell_printf(const char *fmt, ...)
{
    char buffer[192];
    va_list args;

    va_start(args, fmt);
    int len = vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);

    if (len <= 0) {
        return;
    }

    if ((size_t)len >= sizeof(buffer)) {
        len = (int)sizeof(buffer) - 1;
    }
    (void)HAL_UART_Transmit(&huart1, (uint8_t *)buffer, (uint16_t)len, 0xFFFFU);
}

void lua_shell_rx_byte_from_isr(uint8_t ch)
{
    uint32_t next = (s_lua_shell_rx_head + 1U) % LUA_SHELL_RX_RING_SIZE;

    if (next == s_lua_shell_rx_tail) {
        g_lua_shell_rx_overflow_count++;
        return;
    }

    s_lua_shell_rx_ring[s_lua_shell_rx_head] = ch;
    s_lua_shell_rx_head = next;
    g_lua_shell_rx_count++;
}

void lua_shell_usart1_irq_handler(void)
{
    if (huart1.Instance == NULL) {
        return;
    }

    while (__HAL_UART_GET_FLAG(&huart1, UART_FLAG_RXNE) != RESET) {
        uint8_t ch = (uint8_t)(huart1.Instance->RDR & 0xFFU);
        lua_shell_rx_byte_from_isr(ch);
    }

    if (__HAL_UART_GET_FLAG(&huart1, UART_FLAG_ORE) != RESET) {
        __HAL_UART_CLEAR_OREFLAG(&huart1);
    }
}

static int shell_read_char(uint8_t *ch)
{
    if ((ch == NULL) || (s_lua_shell_rx_tail == s_lua_shell_rx_head)) {
        return 0;
    }

    *ch = s_lua_shell_rx_ring[s_lua_shell_rx_tail];
    s_lua_shell_rx_tail = (s_lua_shell_rx_tail + 1U) % LUA_SHELL_RX_RING_SIZE;
    return 1;
}

static char *trim_left(char *text)
{
    while ((*text == ' ') || (*text == '\t')) {
        text++;
    }
    return text;
}

static void trim_right(char *text)
{
    size_t len = strlen(text);
    while ((len > 0U) && ((text[len - 1U] == ' ') || (text[len - 1U] == '\t'))) {
        text[len - 1U] = '\0';
        len--;
    }
}

static const char *tx_status_text(UINT status)
{
    switch (status) {
    case TX_SUCCESS:
        return "OK";
    case TX_NOT_AVAILABLE:
        return "BUSY";
    default:
        return "ERROR";
    }
}

static void shell_print_help(void)
{
    shell_write("\r\nLua shell commands:\r\n");
    shell_write("  help\r\n");
    shell_write("  lua run [path]\r\n");
    shell_write("  lua stop\r\n");
    shell_write("  lua status\r\n");
    shell_write("  lua heap\r\n");
    shell_write("  lua log\r\n");
    shell_write("  lua selftest\r\n");
}

static void shell_print_status(void)
{
    lua_engine_stats_t stats;
    lua_service_get_stats(&stats);

    shell_printf("\r\nstatus=%s run_count=%lu\r\n",
                 lua_engine_status_text(stats.status),
                 (unsigned long)stats.run_count);
    shell_printf("source=%s\r\n", stats.source_path[0] ? stats.source_path : "(none)");
    shell_printf("last_error=%s\r\n", stats.last_error[0] ? stats.last_error : "(none)");
    shell_printf("last_output=%s\r\n", stats.last_output[0] ? stats.last_output : "(none)");
    shell_printf("heap used=%lu free=%lu max=%lu\r\n",
                 (unsigned long)stats.heap_used,
                 (unsigned long)stats.heap_free,
                 (unsigned long)stats.heap_max_used);
    shell_printf("log write=%lu dropped=%lu\r\n",
                 (unsigned long)stats.log_write_pos,
                 (unsigned long)stats.log_dropped);
}

static void shell_print_heap(void)
{
    lua_engine_stats_t stats;
    lua_service_get_stats(&stats);
    shell_printf("\r\nheap used=%lu free=%lu max=%lu\r\n",
                 (unsigned long)stats.heap_used,
                 (unsigned long)stats.heap_free,
                 (unsigned long)stats.heap_max_used);
}

static void shell_print_log(void)
{
    uint32_t write_pos = g_lua_log_write_pos;
    uint32_t count = (write_pos < LUA_ENGINE_LOG_RING_SIZE) ? write_pos : LUA_ENGINE_LOG_RING_SIZE;
    uint32_t start = write_pos - count;
    char chunk[65];
    uint32_t chunk_len = 0U;

    shell_write("\r\n--- lua log ---\r\n");
    for (uint32_t i = 0U; i < count; i++) {
        uint32_t ring_pos = (start + i) % LUA_ENGINE_LOG_RING_SIZE;
        chunk[chunk_len++] = g_lua_log_ring[ring_pos];
        if (chunk_len == (sizeof(chunk) - 1U)) {
            chunk[chunk_len] = '\0';
            shell_write(chunk);
            chunk_len = 0U;
        }
    }
    if (chunk_len > 0U) {
        chunk[chunk_len] = '\0';
        shell_write(chunk);
    }
    shell_write("\r\n--- end ---\r\n");
}

static void shell_run_script(char *path)
{
    path = trim_left(path);
    trim_right(path);

    UINT status = (path[0] == '\0') ? lua_service_run_default_file() : lua_service_run_file(path);
    shell_printf("\r\nlua run: %s (%u)\r\n", tx_status_text(status), (unsigned)status);
}

static void shell_process_lua_command(char *args)
{
    args = trim_left(args);
    trim_right(args);

    if ((strcmp(args, "run") == 0) || (strncmp(args, "run ", 4) == 0)) {
        shell_run_script(args + 3);
    } else if (strcmp(args, "stop") == 0) {
        lua_service_request_stop();
        shell_write("\r\nlua stop requested\r\n");
    } else if (strcmp(args, "status") == 0) {
        shell_print_status();
    } else if (strcmp(args, "heap") == 0) {
        shell_print_heap();
    } else if (strcmp(args, "log") == 0) {
        shell_print_log();
    } else if (strcmp(args, "selftest") == 0) {
        UINT status = lua_service_run_builtin_self_test();
        shell_printf("\r\nlua selftest: %s (%u)\r\n", tx_status_text(status), (unsigned)status);
    } else {
        shell_write("\r\nunknown lua command\r\n");
        shell_print_help();
    }
}

static void shell_process_line(char *line)
{
    char *cmd = trim_left(line);
    trim_right(cmd);

    if (cmd[0] == '\0') {
        return;
    }

    size_t len = strlen(cmd);
    if (len >= sizeof(g_lua_shell_last_line)) {
        len = sizeof(g_lua_shell_last_line) - 1U;
    }
    memcpy((void *)g_lua_shell_last_line, cmd, len);
    g_lua_shell_last_line[len] = '\0';
    g_lua_shell_line_count++;

    if (strcmp(cmd, "help") == 0) {
        shell_print_help();
    } else if (strncmp(cmd, "lua ", 4) == 0) {
        shell_process_lua_command(cmd + 4);
    } else {
        shell_write("\r\nunknown command\r\n");
        shell_print_help();
    }
}

static VOID lua_shell_thread_entry(ULONG id)
{
    char line[LUA_SHELL_LINE_SIZE];
    uint32_t pos = 0U;
    uint8_t ch;

    TX_PARAMETER_NOT_USED(id);
    shell_write("\r\nLua command shell ready. Type help.\r\n");

    while (1) {
        while (shell_read_char(&ch) != 0) {
            if ((ch == '\r') || (ch == '\n')) {
                if (pos > 0U) {
                    line[pos] = '\0';
                    shell_process_line(line);
                    pos = 0U;
                }
            } else if ((ch == '\b') || (ch == 0x7FU)) {
                if (pos > 0U) {
                    pos--;
                }
            } else if ((ch >= 0x20U) && (ch < 0x7FU)) {
                if (pos < (LUA_SHELL_LINE_SIZE - 1U)) {
                    line[pos++] = (char)ch;
                } else {
                    pos = 0U;
                    shell_write("\r\nline too long\r\n");
                }
            }
        }

        tx_thread_sleep(1U);
    }
}

UINT lua_shell_start(void)
{
    if (s_lua_shell_started != 0U) {
        return TX_SUCCESS;
    }

    s_lua_shell_rx_head = 0U;
    s_lua_shell_rx_tail = 0U;
    g_lua_shell_rx_count = 0U;
    g_lua_shell_rx_overflow_count = 0U;
    g_lua_shell_line_count = 0U;
    g_lua_shell_last_line[0] = '\0';

    __HAL_UART_ENABLE_IT(&huart1, UART_IT_RXNE);

    UINT status = tx_thread_create(&s_lua_shell_thread,
                                   "Lua Shell Thread",
                                   lua_shell_thread_entry,
                                   0,
                                   s_lua_shell_stack,
                                   sizeof(s_lua_shell_stack),
                                   LUA_SHELL_THREAD_PRIORITY,
                                   LUA_SHELL_THREAD_PRIORITY,
                                   TX_NO_TIME_SLICE,
                                   TX_AUTO_START);
    if (status == TX_SUCCESS) {
        s_lua_shell_started = 1U;
    }
    return status;
}
