#include "lua_shell.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ff.h"
#include "fs_sdnand.h"
#include "lua_engine.h"
#include "lua_script_paths.h"
#include "lua_service.h"
#include "uart.h"
#include "usart.h"

#define LUA_SHELL_THREAD_STACK_SIZE  (4U * 1024U)
#define LUA_SHELL_THREAD_PRIORITY    16U
#define LUA_SHELL_LINE_SIZE          128U
#define LUA_SHELL_RX_RING_SIZE       2048U
#define LUA_SHELL_LOG_TAIL_DEFAULT   512U
#define LUA_SHELL_CAT_MAX_BYTES      2048U
#define LUA_SHELL_UPLOAD_CHUNK_SIZE  128U
#define LUA_SHELL_UPLOAD_IDLE_LIMIT  10000U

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
    shell_write("  lua run [path] [timeout=<ms>]\r\n");
    shell_write("  lua put <path.lua> size=<bytes> crc=<hex> [force]\r\n");
    shell_write("  lua roots\r\n");
    shell_write("  lua config\r\n");
    shell_write("  lua autorun on|off|status\r\n");
    shell_write("  lua stop\r\n");
    shell_write("  lua status\r\n");
    shell_write("  lua heap\r\n");
    shell_write("  lua log [tail [n]|clear|stats]\r\n");
    shell_write("  lua history\r\n");
    shell_write("  lua ls [path]\r\n");
    shell_write("  lua cat <path>\r\n");
    shell_write("  lua stat <path>\r\n");
    shell_write("  lua mkdir <path>\r\n");
    shell_write("  lua rm <path>\r\n");
    shell_write("  lua selftest\r\n");
}

static void shell_print_config(void)
{
    lua_config_t config;
    lua_service_get_config(&config);

    shell_printf("\r\nconfig=%s path=%s\r\n", lua_config_status_text(config.status), LUA_CONFIG_PATH);
    shell_printf("autorun=%s\r\n", config.autorun ? "on" : "off");
    shell_printf("default_script=%s\r\n", config.default_script);
    shell_printf("timeout_ms=%lu\r\n", (unsigned long)config.timeout_ms);
    shell_printf("log_level=%s\r\n", config.log_level);
    shell_printf("error=%s\r\n", config.error[0] ? config.error : "(none)");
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

static void shell_process_autorun_command(char *args)
{
    args = trim_left(args);
    trim_right(args);

    if (strcmp(args, "status") == 0) {
        shell_print_config();
        return;
    }

    if ((strcmp(args, "on") == 0) || (strcmp(args, "off") == 0)) {
        FRESULT res = lua_service_set_autorun(strcmp(args, "on") == 0);
        if (res == FR_OK) {
            shell_printf("\r\nlua autorun %s: OK\r\n", args);
        } else {
            shell_printf("\r\nlua autorun %s failed: %u\r\n", args, (unsigned)res);
        }
        return;
    }

    shell_write("\r\nusage: lua autorun on|off|status\r\n");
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

static void shell_print_log_tail(uint32_t requested)
{
    uint32_t write_pos = g_lua_log_write_pos;
    uint32_t count = (write_pos < LUA_ENGINE_LOG_RING_SIZE) ? write_pos : LUA_ENGINE_LOG_RING_SIZE;
    if ((requested > 0U) && (requested < count)) {
        count = requested;
    }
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

static void shell_print_log_stats(void)
{
    lua_engine_log_stats_t stats;
    lua_engine_get_log_stats(&stats);
    shell_printf("\r\nlog write=%lu dropped=%lu capacity=%lu\r\n",
                 (unsigned long)stats.write_pos,
                 (unsigned long)stats.dropped,
                 (unsigned long)stats.capacity);
}

static uint32_t parse_u32_or_default(const char *text, uint32_t default_value)
{
    if ((text == NULL) || (text[0] == '\0')) {
        return default_value;
    }

    char *end = NULL;
    unsigned long value = strtoul(text, &end, 10);
    if ((end == text) || ((end != NULL) && (*trim_left(end) != '\0'))) {
        return default_value;
    }
    return (uint32_t)value;
}

static int parse_key_u32(const char *args, const char *key, uint32_t *value)
{
    const char *pos = strstr(args, key);
    char *end = NULL;

    if ((pos == NULL) || (value == NULL)) {
        return 0;
    }

    pos += strlen(key);
    unsigned long parsed = strtoul(pos, &end, 0);
    if (end == pos) {
        return 0;
    }

    *value = (uint32_t)parsed;
    return 1;
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *data, uint32_t len)
{
    for (uint32_t i = 0U; i < len; i++) {
        crc ^= data[i];
        for (uint32_t bit = 0U; bit < 8U; bit++) {
            crc = (crc >> 1U) ^ ((crc & 1U) ? 0xEDB88320UL : 0U);
        }
    }
    return crc;
}

static int lua_is_busy_for_upload(void)
{
    lua_engine_stats_t stats;
    lua_service_get_stats(&stats);
    return (stats.status == LUA_ENGINE_STATUS_LOADING) || (stats.status == LUA_ENGINE_STATUS_RUNNING);
}

static int path_is_script_root(const char *path)
{
    for (uint32_t i = 0U; i < lua_script_root_count(); i++) {
        if (strcmp(path, lua_script_root_at(i)) == 0) {
            return 1;
        }
    }
    return 0;
}

static void shell_print_roots(void)
{
    shell_write("\r\nlua script roots:\r\n");
    for (uint32_t i = 0U; i < lua_script_root_count(); i++) {
        shell_printf("  %s\r\n", lua_script_root_at(i));
    }
}

static FRESULT ensure_parent_dirs(const char *path)
{
    char scratch[LUA_SCRIPT_PATH_SIZE];
    size_t len;

    if ((path == NULL) || (snprintf(scratch, sizeof(scratch), "%s", path) >= (int)sizeof(scratch))) {
        return FR_INVALID_PARAMETER;
    }

    len = strlen(scratch);
    for (size_t i = 3U; i < len; i++) {
        if (scratch[i] != '/') {
            continue;
        }
        scratch[i] = '\0';
        FRESULT res = f_mkdir(scratch);
        if ((res != FR_OK) && (res != FR_EXIST)) {
            scratch[i] = '/';
            return res;
        }
        scratch[i] = '/';
    }

    return FR_OK;
}

static int read_upload_bytes(uint8_t *buffer, uint32_t len)
{
    uint32_t got = 0U;
    uint32_t idle_ticks = 0U;
    uint8_t ch;

    while (got < len) {
        if (shell_read_char(&ch) != 0) {
            buffer[got++] = ch;
            idle_ticks = 0U;
            continue;
        }

        tx_thread_sleep(1U);
        idle_ticks++;
        if (idle_ticks > LUA_SHELL_UPLOAD_IDLE_LIMIT) {
            return 0;
        }
    }

    return 1;
}

static int discard_upload_line_tail(void)
{
    uint8_t ch;

    while (shell_read_char(&ch) != 0) {
        if ((ch != '\r') && (ch != '\n')) {
            return 0;
        }
    }
    return 1;
}

static void shell_process_log_command(char *args)
{
    args = trim_left(args);
    trim_right(args);

    if (args[0] == '\0') {
        shell_print_log_tail(LUA_SHELL_LOG_TAIL_DEFAULT);
    } else if (strcmp(args, "clear") == 0) {
        lua_engine_log_clear();
        shell_write("\r\nlua log cleared\r\n");
    } else if (strcmp(args, "stats") == 0) {
        shell_print_log_stats();
    } else if ((strcmp(args, "tail") == 0) || (strncmp(args, "tail ", 5) == 0)) {
        shell_print_log_tail(parse_u32_or_default(trim_left(args + 4), LUA_SHELL_LOG_TAIL_DEFAULT));
    } else {
        shell_write("\r\nunknown lua log command\r\n");
    }
}

static int build_lua_fs_path(const char *input, char *out, size_t out_size, int allow_empty)
{
    return lua_script_path_normalize_dir(input, out, out_size, allow_empty);
}

static int build_lua_script_path(const char *input, char *out, size_t out_size)
{
    return lua_script_path_normalize_file(input, out, out_size);
}

static void shell_lua_ls(char *args)
{
    char path[LUA_SCRIPT_PATH_SIZE];
    DIR dir;
    FILINFO info;
    FRESULT res;

    trim_right(args);
    if (!build_lua_fs_path(args, path, sizeof(path), 1)) {
        shell_write("\r\ninvalid lua path\r\n");
        return;
    }

    res = fs_sdnand_mount(1);
    if (res != FR_OK) {
        shell_printf("\r\nmount failed: %u\r\n", (unsigned)res);
        return;
    }

    res = f_opendir(&dir, path);
    if (res != FR_OK) {
        shell_printf("\r\nls failed: %u\r\n", (unsigned)res);
        return;
    }

    shell_printf("\r\n%s\r\n", path);
    while (f_readdir(&dir, &info) == FR_OK && info.fname[0] != '\0') {
        shell_printf("%c %10lu %s\r\n",
                     ((info.fattrib & AM_DIR) != 0U) ? 'd' : '-',
                     (unsigned long)info.fsize,
                     info.fname);
    }
    (void)f_closedir(&dir);
}

static void shell_lua_cat(char *args)
{
    char path[LUA_SCRIPT_PATH_SIZE];
    FIL file;
    char buffer[129];
    UINT bytes_read;
    uint32_t total = 0U;
    FRESULT res;

    trim_right(args);
    if (!build_lua_fs_path(args, path, sizeof(path), 0)) {
        shell_write("\r\ninvalid lua path\r\n");
        return;
    }

    res = fs_sdnand_mount(1);
    if (res != FR_OK) {
        shell_printf("\r\nmount failed: %u\r\n", (unsigned)res);
        return;
    }

    res = f_open(&file, path, FA_READ | FA_OPEN_EXISTING);
    if (res != FR_OK) {
        shell_printf("\r\ncat failed: %u\r\n", (unsigned)res);
        return;
    }

    shell_printf("\r\n--- %s ---\r\n", path);
    do {
        uint32_t remaining = LUA_SHELL_CAT_MAX_BYTES - total;
        UINT want = (remaining > (sizeof(buffer) - 1U)) ? (UINT)(sizeof(buffer) - 1U) : (UINT)remaining;
        if (want == 0U) {
            break;
        }
        res = f_read(&file, buffer, want, &bytes_read);
        if ((res != FR_OK) || (bytes_read == 0U)) {
            break;
        }
        buffer[bytes_read] = '\0';
        shell_write(buffer);
        total += bytes_read;
    } while (total < LUA_SHELL_CAT_MAX_BYTES);
    (void)f_close(&file);

    if (total >= LUA_SHELL_CAT_MAX_BYTES) {
        shell_write("\r\n--- truncated ---");
    }
    shell_write("\r\n--- end ---\r\n");
}

static void shell_lua_stat(char *args)
{
    char path[LUA_SCRIPT_PATH_SIZE];
    FILINFO info;
    FRESULT res;

    trim_right(args);
    if (!build_lua_fs_path(args, path, sizeof(path), 0) || path_is_script_root(path)) {
        shell_write("\r\ninvalid lua path\r\n");
        return;
    }

    res = fs_sdnand_mount(1);
    if (res != FR_OK) {
        shell_printf("\r\nmount failed: %u\r\n", (unsigned)res);
        return;
    }

    res = f_stat(path, &info);
    if (res != FR_OK) {
        shell_printf("\r\nstat failed: %u\r\n", (unsigned)res);
        return;
    }

    shell_printf("\r\npath=%s\r\nsize=%lu\r\nattr=0x%02x\r\n",
                 path,
                 (unsigned long)info.fsize,
                 (unsigned)info.fattrib);
}

static void shell_lua_mkdir(char *args)
{
    char path[LUA_SCRIPT_PATH_SIZE];
    FRESULT res;

    trim_right(args);
    if (!build_lua_fs_path(args, path, sizeof(path), 0)) {
        shell_write("\r\ninvalid lua path\r\n");
        return;
    }

    res = fs_sdnand_mount(1);
    if (res != FR_OK) {
        shell_printf("\r\nmount failed: %u\r\n", (unsigned)res);
        return;
    }

    res = f_mkdir(path);
    shell_printf("\r\nmkdir %s: %u\r\n", path, (unsigned)res);
}

static void shell_lua_rm(char *args)
{
    char path[LUA_SCRIPT_PATH_SIZE];
    FILINFO info;
    FRESULT res;

    trim_right(args);
    if (!build_lua_script_path(args, path, sizeof(path))) {
        shell_write("\r\ninvalid lua path\r\n");
        return;
    }

    res = fs_sdnand_mount(1);
    if (res != FR_OK) {
        shell_printf("\r\nmount failed: %u\r\n", (unsigned)res);
        return;
    }

    res = f_stat(path, &info);
    if (res != FR_OK) {
        shell_printf("\r\nrm stat failed: %u\r\n", (unsigned)res);
        return;
    }
    if ((info.fattrib & AM_DIR) != 0U) {
        shell_write("\r\nrm refuses directories\r\n");
        return;
    }

    res = f_unlink(path);
    shell_printf("\r\nrm %s: %u\r\n", path, (unsigned)res);
}

static int split_first_token(char *args, char **token, char **rest)
{
    args = trim_left(args);
    if (args[0] == '\0') {
        return 0;
    }

    *token = args;
    while ((*args != '\0') && (*args != ' ') && (*args != '\t')) {
        args++;
    }
    if (*args != '\0') {
        *args = '\0';
        args++;
    }
    *rest = trim_left(args);
    return 1;
}

static int has_force_option(const char *args)
{
    const char *p = args;
    while ((p != NULL) && (*p != '\0')) {
        while ((*p == ' ') || (*p == '\t')) {
            p++;
        }
        if (strncmp(p, "force", 5) == 0 && ((p[5] == '\0') || (p[5] == ' ') || (p[5] == '\t'))) {
            return 1;
        }
        p = strchr(p, ' ');
    }
    return 0;
}

static void shell_lua_put(char *args)
{
    char *path_arg;
    char *options;
    char target[LUA_SCRIPT_PATH_SIZE];
    char temp[LUA_SCRIPT_PATH_SIZE + 6U];
    uint32_t size = 0U;
    uint32_t expected_crc = 0U;
    uint32_t actual_crc = 0xFFFFFFFFUL;
    uint32_t written_total = 0U;
    uint8_t buffer[LUA_SHELL_UPLOAD_CHUNK_SIZE];
    FIL file;
    FILINFO info;
    FRESULT res;
    int file_open = 0;
    int force;
    uint32_t overflow_start;

    trim_right(args);
    if (!split_first_token(args, &path_arg, &options) ||
        !build_lua_script_path(path_arg, target, sizeof(target)) ||
        !parse_key_u32(options, "size=", &size) ||
        !parse_key_u32(options, "crc=", &expected_crc) ||
        (size == 0U) ||
        (size > LUA_SCRIPT_UPLOAD_MAX_SIZE)) {
        shell_write("\r\nusage: lua put <path.lua> size=<bytes> crc=<hex> [force]\r\n");
        return;
    }

    force = has_force_option(options);
    if (lua_is_busy_for_upload()) {
        shell_write("\r\nlua put refused: runtime busy\r\n");
        return;
    }

    if (snprintf(temp, sizeof(temp), "%s.part", target) >= (int)sizeof(temp)) {
        shell_write("\r\nlua put failed: path too long\r\n");
        return;
    }

    res = fs_sdnand_mount(1);
    if (res != FR_OK) {
        shell_printf("\r\nmount failed: %u\r\n", (unsigned)res);
        return;
    }

    res = ensure_parent_dirs(target);
    if (res != FR_OK) {
        shell_printf("\r\nmkdir parent failed: %u\r\n", (unsigned)res);
        return;
    }

    res = f_stat(target, &info);
    if (res == FR_OK) {
        if ((info.fattrib & AM_DIR) != 0U) {
            shell_write("\r\nlua put refused: target is directory\r\n");
            return;
        }
        if (!force) {
            shell_write("\r\nlua put refused: target exists, use force\r\n");
            return;
        }
    } else if ((res != FR_NO_FILE) && (res != FR_NO_PATH)) {
        shell_printf("\r\nstat failed: %u\r\n", (unsigned)res);
        return;
    }

    (void)f_unlink(temp);
    res = f_open(&file, temp, FA_CREATE_ALWAYS | FA_WRITE);
    if (res != FR_OK) {
        shell_printf("\r\nopen temp failed: %u\r\n", (unsigned)res);
        return;
    }
    file_open = 1;

    overflow_start = g_lua_shell_rx_overflow_count;
    if (!discard_upload_line_tail()) {
        shell_write("\r\nlua put failed: unexpected buffered input\r\n");
        goto fail;
    }
    shell_printf("\r\nREADY chunk=%u size=%lu\r\n",
                 (unsigned)LUA_SHELL_UPLOAD_CHUNK_SIZE,
                 (unsigned long)size);

    while (written_total < size) {
        uint32_t remaining = size - written_total;
        uint32_t want = (remaining > LUA_SHELL_UPLOAD_CHUNK_SIZE) ? LUA_SHELL_UPLOAD_CHUNK_SIZE : remaining;
        UINT bytes_written = 0U;

        if (!read_upload_bytes(buffer, want)) {
            shell_write("\r\nlua put failed: upload timeout\r\n");
            goto fail;
        }
        if (g_lua_shell_rx_overflow_count != overflow_start) {
            shell_write("\r\nlua put failed: rx overflow\r\n");
            goto fail;
        }

        actual_crc = crc32_update(actual_crc, buffer, want);
        res = f_write(&file, buffer, (UINT)want, &bytes_written);
        if ((res != FR_OK) || (bytes_written != (UINT)want)) {
            shell_printf("\r\nwrite failed: %u\r\n", (unsigned)res);
            goto fail;
        }

        written_total += want;
        if (written_total < size) {
            uint32_t next = size - written_total;
            if (next > LUA_SHELL_UPLOAD_CHUNK_SIZE) {
                next = LUA_SHELL_UPLOAD_CHUNK_SIZE;
            }
            shell_printf("NEXT offset=%lu chunk=%lu\r\n",
                         (unsigned long)written_total,
                         (unsigned long)next);
        }
    }

    actual_crc ^= 0xFFFFFFFFUL;
    res = f_close(&file);
    file_open = 0;
    if (res != FR_OK) {
        shell_printf("\r\nclose failed: %u\r\n", (unsigned)res);
        goto fail_closed;
    }

    if (actual_crc != expected_crc) {
        shell_printf("\r\nCRC_ERROR expected=%08lx actual=%08lx\r\n",
                     (unsigned long)expected_crc,
                     (unsigned long)actual_crc);
        goto fail_closed;
    }

    if (force) {
        (void)f_unlink(target);
    }
    res = f_rename(temp, target);
    if (res != FR_OK) {
        shell_printf("\r\nrename failed: %u\r\n", (unsigned)res);
        goto fail_closed;
    }

    shell_printf("OK path=%s size=%lu crc=%08lx\r\n",
                 target,
                 (unsigned long)size,
                 (unsigned long)actual_crc);
    return;

fail:
    if (file_open) {
        (void)f_close(&file);
    }
fail_closed:
    (void)f_unlink(temp);
}

static void shell_print_history(void)
{
    lua_engine_history_record_t record;
    uint32_t count = lua_service_get_history_count();

    shell_write("\r\nseq status elapsed start heap source error\r\n");
    for (uint32_t i = 0U; i < count; i++) {
        if (lua_service_get_history(i, &record) == 0) {
            continue;
        }
        shell_printf("%lu %s %lums %lu %lu %s %s\r\n",
                     (unsigned long)record.sequence,
                     lua_engine_status_text(record.status),
                     (unsigned long)record.elapsed_ms,
                     (unsigned long)record.start_ms,
                     (unsigned long)record.heap_max_used,
                     record.source_path,
                     record.error[0] ? record.error : "-");
    }
}

static void shell_run_script(char *path)
{
    uint32_t timeout_ms = 0U;
    char *token;
    char normalized_path[LUA_SCRIPT_PATH_SIZE];
    char selected_path[LUA_SCRIPT_PATH_SIZE];

    path = trim_left(path);
    trim_right(path);

    token = strstr(path, " timeout=");
    if (token != NULL) {
        *token = '\0';
        timeout_ms = parse_u32_or_default(token + 9, 0U);
        trim_right(path);
    } else if (strncmp(path, "timeout=", 8) == 0) {
        timeout_ms = parse_u32_or_default(path + 8, 0U);
        path[0] = '\0';
    }

    if (path[0] != '\0') {
        if (!build_lua_script_path(path, normalized_path, sizeof(normalized_path))) {
            shell_write("\r\ninvalid lua path\r\n");
            return;
        }
        path = normalized_path;
    }

    if (path[0] == '\0') {
        lua_config_t config;
        lua_service_get_config(&config);
        if (snprintf(selected_path, sizeof(selected_path), "%s", config.default_script) >= (int)sizeof(selected_path)) {
            shell_write("\r\nconfigured path too long\r\n");
            return;
        }
        path = selected_path;
    }

    UINT status = lua_service_run_file_ex(path, timeout_ms);
    shell_printf("\r\nlua run: %s (%u)\r\n", tx_status_text(status), (unsigned)status);
}

static void shell_process_lua_command(char *args)
{
    args = trim_left(args);
    trim_right(args);

    if ((strcmp(args, "run") == 0) || (strncmp(args, "run ", 4) == 0)) {
        shell_run_script(args + 3);
    } else if (strncmp(args, "put ", 4) == 0) {
        shell_lua_put(args + 4);
    } else if (strcmp(args, "roots") == 0) {
        shell_print_roots();
    } else if (strcmp(args, "config") == 0) {
        shell_print_config();
    } else if ((strcmp(args, "autorun") == 0) || (strncmp(args, "autorun ", 8) == 0)) {
        shell_process_autorun_command(args + 7);
    } else if (strcmp(args, "stop") == 0) {
        lua_service_request_stop();
        shell_write("\r\nlua stop requested\r\n");
    } else if (strcmp(args, "status") == 0) {
        shell_print_status();
    } else if (strcmp(args, "heap") == 0) {
        shell_print_heap();
    } else if ((strcmp(args, "log") == 0) || (strncmp(args, "log ", 4) == 0)) {
        shell_process_log_command(args + 3);
    } else if (strcmp(args, "history") == 0) {
        shell_print_history();
    } else if ((strcmp(args, "ls") == 0) || (strncmp(args, "ls ", 3) == 0)) {
        shell_lua_ls(args + 2);
    } else if (strncmp(args, "cat ", 4) == 0) {
        shell_lua_cat(args + 4);
    } else if (strncmp(args, "stat ", 5) == 0) {
        shell_lua_stat(args + 5);
    } else if (strncmp(args, "mkdir ", 6) == 0) {
        shell_lua_mkdir(args + 6);
    } else if (strncmp(args, "rm ", 3) == 0) {
        shell_lua_rm(args + 3);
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
