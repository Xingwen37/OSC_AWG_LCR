#include "esp8266_lua_service.h"

#include "esp8266_at_parser.h"
#include "esp8266_transport.h"
#include "ff.h"
#include "fs_sdnand.h"
#include "lua_engine.h"
#include "lua_script_paths.h"
#include "lua_service.h"
#include "tx_api.h"

#include <stdbool.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WIFI_LUA_CMD_MAX       192U
#define WIFI_LUA_RX_LINE_MAX   224U
#define WIFI_LUA_TX_QUEUE_DEPTH 8U
#define WIFI_LUA_TX_MAX        256U
#define WIFI_LUA_LOG_TAIL_MAX  384U
#define WIFI_LUA_UPLOAD_IDLE_TIMEOUT_MS 10000U

#ifndef ESP8266_UART_BAUDRATE
#define ESP8266_UART_BAUDRATE 460800U
#endif

typedef struct {
    uint8_t used;
    uint32_t link_id;
    char data[WIFI_LUA_TX_MAX];
} wifi_lua_tx_item_t;

typedef struct {
    uint8_t active;
    uint8_t force;
    uint32_t link_id;
    uint32_t expected_size;
    uint32_t expected_crc;
    uint32_t actual_crc;
    uint32_t received;
    uint32_t overflow_start;
    uint32_t last_rx_ms;
    FIL file;
    char target[LUA_SCRIPT_PATH_SIZE];
    char temp[LUA_SCRIPT_PATH_SIZE + 6U];
} wifi_lua_upload_t;

volatile uint32_t g_esp8266_lua_service_ready;
volatile uint32_t g_esp8266_lua_service_loop_running;
volatile uint32_t g_esp8266_lua_service_rx_count;
volatile uint32_t g_esp8266_lua_service_tx_count;
volatile uint32_t g_esp8266_lua_service_bad_cmd_count;
volatile uint32_t g_esp8266_lua_service_parse_error_count;
volatile uint32_t g_esp8266_lua_service_upload_count;
volatile uint32_t g_esp8266_lua_service_upload_error_count;
volatile uint32_t g_esp8266_lua_service_rx_overflow_count;
volatile uint32_t g_esp8266_lua_service_tx_queue_full_count;
volatile uint32_t g_esp8266_lua_service_uart_error_count;
volatile uint32_t g_esp8266_lua_service_uart_baudrate;
volatile uint32_t g_esp8266_lua_service_mode;
volatile uint32_t g_esp8266_lua_service_phase;
volatile uint32_t g_esp8266_lua_service_connection_state;
volatile esp8266_status_t g_esp8266_lua_service_init_status;
volatile esp8266_status_t g_esp8266_lua_service_at_status;
volatile esp8266_status_t g_esp8266_lua_service_cwmode_status;
volatile esp8266_status_t g_esp8266_lua_service_cwjap_status;
volatile esp8266_status_t g_esp8266_lua_service_cipmux_status;
volatile esp8266_status_t g_esp8266_lua_service_cipserver_status;
volatile esp8266_status_t g_esp8266_lua_service_cifsr_status;
volatile esp8266_status_t g_esp8266_lua_service_last_send_status;
volatile int32_t g_esp8266_lua_service_active_link_id;
volatile char g_esp8266_lua_service_last_cmd[160];
volatile char g_esp8266_lua_service_last_response[256];
volatile char g_esp8266_lua_service_last_at_error[160];
volatile char g_esp8266_lua_service_ip_info[160];

static esp8266_at_parser_t s_parser;
static char s_rx_line[WIFI_LUA_RX_LINE_MAX];
static uint32_t s_rx_line_len;
static wifi_lua_tx_item_t s_tx_queue[WIFI_LUA_TX_QUEUE_DEPTH];
static uint32_t s_tx_head;
static uint32_t s_tx_tail;
static uint32_t s_pending_close_mask;
static wifi_lua_upload_t s_upload;

static void copy_volatile_string(volatile char *dst, size_t dst_size, const char *src)
{
    if ((dst == NULL) || (dst_size == 0U)) {
        return;
    }
    if (src == NULL) {
        src = "";
    }
    size_t len = strlen(src);
    if (len >= dst_size) {
        len = dst_size - 1U;
    }
    memcpy((char *)dst, src, len);
    ((char *)dst)[len] = '\0';
}

static void reset_debug_state(void)
{
    g_esp8266_lua_service_ready = 0U;
    g_esp8266_lua_service_loop_running = 0U;
    g_esp8266_lua_service_rx_count = 0U;
    g_esp8266_lua_service_tx_count = 0U;
    g_esp8266_lua_service_bad_cmd_count = 0U;
    g_esp8266_lua_service_parse_error_count = 0U;
    g_esp8266_lua_service_upload_count = 0U;
    g_esp8266_lua_service_upload_error_count = 0U;
    g_esp8266_lua_service_rx_overflow_count = 0U;
    g_esp8266_lua_service_tx_queue_full_count = 0U;
    g_esp8266_lua_service_uart_error_count = 0U;
    g_esp8266_lua_service_uart_baudrate = 0U;
    g_esp8266_lua_service_mode = ESP8266_TCP_TEST_MODE;
    g_esp8266_lua_service_phase = 0U;
    g_esp8266_lua_service_connection_state = 0U;
    g_esp8266_lua_service_init_status = ESP8266_TIMEOUT;
    g_esp8266_lua_service_at_status = ESP8266_TIMEOUT;
    g_esp8266_lua_service_cwmode_status = ESP8266_TIMEOUT;
    g_esp8266_lua_service_cwjap_status = ESP8266_TIMEOUT;
    g_esp8266_lua_service_cipmux_status = ESP8266_TIMEOUT;
    g_esp8266_lua_service_cipserver_status = ESP8266_TIMEOUT;
    g_esp8266_lua_service_cifsr_status = ESP8266_TIMEOUT;
    g_esp8266_lua_service_last_send_status = ESP8266_TIMEOUT;
    g_esp8266_lua_service_active_link_id = -1;
    memset((void *)g_esp8266_lua_service_last_cmd, 0, sizeof(g_esp8266_lua_service_last_cmd));
    memset((void *)g_esp8266_lua_service_last_response, 0, sizeof(g_esp8266_lua_service_last_response));
    memset((void *)g_esp8266_lua_service_last_at_error, 0, sizeof(g_esp8266_lua_service_last_at_error));
    memset((void *)g_esp8266_lua_service_ip_info, 0, sizeof(g_esp8266_lua_service_ip_info));
    esp8266_at_parser_init(&s_parser);
    memset(s_rx_line, 0, sizeof(s_rx_line));
    s_rx_line_len = 0U;
    memset(s_tx_queue, 0, sizeof(s_tx_queue));
    memset(&s_upload, 0, sizeof(s_upload));
    s_tx_head = 0U;
    s_tx_tail = 0U;
    s_pending_close_mask = 0U;
}

static char *trim_line(char *line)
{
    char *end;
    while ((*line == ' ') || (*line == '\t') || (*line == '\r') || (*line == '\n')) {
        line++;
    }
    end = line + strlen(line);
    while (end > line) {
        char ch = end[-1];
        if ((ch != ' ') && (ch != '\t') && (ch != '\r') && (ch != '\n')) {
            break;
        }
        end--;
    }
    *end = '\0';
    return line;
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

static uint32_t parse_u32_or_default(const char *text, uint32_t default_value)
{
    if ((text == NULL) || (text[0] == '\0')) {
        return default_value;
    }
    char *end = NULL;
    unsigned long value = strtoul(text, &end, 10);
    if ((end == text) || ((end != NULL) && (*trim_line(end) != '\0'))) {
        return default_value;
    }
    return (uint32_t)value;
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

static int lua_runtime_busy(void)
{
    lua_engine_stats_t stats;
    lua_service_get_stats(&stats);
    return (stats.status == LUA_ENGINE_STATUS_LOADING) || (stats.status == LUA_ENGINE_STATUS_RUNNING);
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

static void remember_response(const char *response)
{
    copy_volatile_string(g_esp8266_lua_service_last_response,
                         sizeof(g_esp8266_lua_service_last_response),
                         response);
}

static bool tx_enqueue(uint32_t link_id, const char *response)
{
    uint32_t next = s_tx_head + 1U;
    if (next >= WIFI_LUA_TX_QUEUE_DEPTH) {
        next = 0U;
    }
    if (next == s_tx_tail) {
        g_esp8266_lua_service_tx_queue_full_count++;
        return false;
    }
    s_tx_queue[s_tx_head].used = 1U;
    s_tx_queue[s_tx_head].link_id = link_id;
    memset(s_tx_queue[s_tx_head].data, 0, sizeof(s_tx_queue[s_tx_head].data));
    strncpy(s_tx_queue[s_tx_head].data, response, sizeof(s_tx_queue[s_tx_head].data) - 1U);
    s_tx_head = next;
    remember_response(response);
    return true;
}

static bool tx_dequeue(wifi_lua_tx_item_t *item)
{
    if ((item == NULL) || (s_tx_tail == s_tx_head) || (s_tx_queue[s_tx_tail].used == 0U)) {
        return false;
    }
    *item = s_tx_queue[s_tx_tail];
    memset(&s_tx_queue[s_tx_tail], 0, sizeof(s_tx_queue[s_tx_tail]));
    s_tx_tail++;
    if (s_tx_tail >= WIFI_LUA_TX_QUEUE_DEPTH) {
        s_tx_tail = 0U;
    }
    return true;
}

static void tx_printf(uint32_t link_id, const char *fmt, ...)
{
    char response[WIFI_LUA_TX_MAX];
    va_list args;
    va_start(args, fmt);
    int len = vsnprintf(response, sizeof(response), fmt, args);
    va_end(args);
    if (len <= 0) {
        return;
    }
    if ((size_t)len >= sizeof(response)) {
        response[sizeof(response) - 2U] = '\n';
        response[sizeof(response) - 1U] = '\0';
    }
    (void)tx_enqueue(link_id, response);
}

static int split_first_token(char *args, char **token, char **rest)
{
    args = trim_line(args);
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
    *rest = trim_line(args);
    return 1;
}

static int has_force_option(const char *args)
{
    const char *p = args;
    while ((p != NULL) && (*p != '\0')) {
        while ((*p == ' ') || (*p == '\t')) {
            p++;
        }
        if ((strncmp(p, "force", 5) == 0) &&
            ((p[5] == '\0') || (p[5] == ' ') || (p[5] == '\t'))) {
            return 1;
        }
        p = strchr(p, ' ');
    }
    return 0;
}

static void upload_abort(uint32_t link_id, const char *reason)
{
    if (s_upload.active != 0U) {
        (void)f_close(&s_upload.file);
        (void)f_unlink(s_upload.temp);
    }
    memset(&s_upload, 0, sizeof(s_upload));
    g_esp8266_lua_service_upload_error_count++;
    tx_printf(link_id, "ERR %s\n", reason);
}

static void upload_finish(uint32_t link_id)
{
    FRESULT res;
    s_upload.actual_crc ^= 0xFFFFFFFFUL;
    res = f_close(&s_upload.file);
    if (res != FR_OK) {
        (void)f_unlink(s_upload.temp);
        memset(&s_upload, 0, sizeof(s_upload));
        tx_printf(link_id, "ERR CLOSE res=%u\n", (unsigned)res);
        return;
    }
    if (s_upload.actual_crc != s_upload.expected_crc) {
        (void)f_unlink(s_upload.temp);
        tx_printf(link_id, "ERR CRC expected=%08lx actual=%08lx\n",
                  (unsigned long)s_upload.expected_crc,
                  (unsigned long)s_upload.actual_crc);
        memset(&s_upload, 0, sizeof(s_upload));
        g_esp8266_lua_service_upload_error_count++;
        return;
    }
    if (s_upload.force != 0U) {
        (void)f_unlink(s_upload.target);
    }
    res = f_rename(s_upload.temp, s_upload.target);
    if (res != FR_OK) {
        (void)f_unlink(s_upload.temp);
        tx_printf(link_id, "ERR RENAME res=%u\n", (unsigned)res);
        memset(&s_upload, 0, sizeof(s_upload));
        g_esp8266_lua_service_upload_error_count++;
        return;
    }
    g_esp8266_lua_service_upload_count++;
    tx_printf(link_id, "OK path=%s size=%lu crc=%08lx\n",
              s_upload.target,
              (unsigned long)s_upload.expected_size,
              (unsigned long)s_upload.actual_crc);
    memset(&s_upload, 0, sizeof(s_upload));
}

static uint32_t upload_consume(uint32_t link_id, const uint8_t *payload, uint32_t len)
{
    uint32_t used = 0U;
    if ((s_upload.active == 0U) || (link_id != s_upload.link_id)) {
        return 0U;
    }
    while ((used < len) && (s_upload.received < s_upload.expected_size)) {
        uint32_t remaining_payload = len - used;
        uint32_t remaining_file = s_upload.expected_size - s_upload.received;
        uint32_t want = remaining_payload < remaining_file ? remaining_payload : remaining_file;
        UINT written = 0U;
        FRESULT res;

        if (want > ESP8266_LUA_SERVICE_UPLOAD_CHUNK) {
            want = ESP8266_LUA_SERVICE_UPLOAD_CHUNK;
        }
        if (g_esp8266_transport_rx_overflow_count != s_upload.overflow_start) {
            upload_abort(link_id, "UPLOAD_OVERFLOW");
            return len;
        }
        s_upload.last_rx_ms = HAL_GetTick();
        s_upload.actual_crc = crc32_update(s_upload.actual_crc, &payload[used], want);
        res = f_write(&s_upload.file, &payload[used], (UINT)want, &written);
        if ((res != FR_OK) || (written != (UINT)want)) {
            upload_abort(link_id, "WRITE");
            return len;
        }
        s_upload.received += want;
        used += want;
        if (s_upload.received >= s_upload.expected_size) {
            upload_finish(link_id);
            break;
        }
        tx_printf(link_id, "NEXT offset=%lu chunk=%u\n",
                  (unsigned long)s_upload.received,
                  (unsigned)ESP8266_LUA_SERVICE_UPLOAD_CHUNK);
    }
    return used;
}

static void command_roots(uint32_t link_id)
{
    char response[WIFI_LUA_TX_MAX];
    size_t used = 0U;
    int n = snprintf(response, sizeof(response), "OK ROOTS");
    if (n > 0) {
        used = (size_t)n;
    }
    for (uint32_t i = 0U; (i < lua_script_root_count()) && (used < sizeof(response)); i++) {
        n = snprintf(&response[used], sizeof(response) - used, " %s", lua_script_root_at(i));
        if (n <= 0) {
            break;
        }
        used += (size_t)n;
    }
    if (used < sizeof(response) - 1U) {
        response[used++] = '\n';
        response[used] = '\0';
    } else {
        response[sizeof(response) - 2U] = '\n';
        response[sizeof(response) - 1U] = '\0';
    }
    (void)tx_enqueue(link_id, response);
}

static void command_lua_status(uint32_t link_id)
{
    lua_engine_stats_t stats;
    lua_service_get_stats(&stats);
    tx_printf(link_id,
              "OK STATUS=%s RUNS=%lu HEAP=%lu/%lu MAX=%lu SRC=%s ERR=%s\n",
              lua_engine_status_text(stats.status),
              (unsigned long)stats.run_count,
              (unsigned long)stats.heap_used,
              (unsigned long)stats.heap_free,
              (unsigned long)stats.heap_max_used,
              stats.source_path[0] ? stats.source_path : "-",
              stats.last_error[0] ? stats.last_error : "-");
}

static void command_history(uint32_t link_id)
{
    lua_engine_history_record_t record;
    uint32_t count = lua_service_get_history_count();
    tx_printf(link_id, "OK HISTORY count=%lu\n", (unsigned long)count);
    for (uint32_t i = 0U; i < count; i++) {
        if (lua_service_get_history(i, &record) == 0) {
            continue;
        }
        tx_printf(link_id, "H %lu %s %lums %s %s\n",
                  (unsigned long)record.sequence,
                  lua_engine_status_text(record.status),
                  (unsigned long)record.elapsed_ms,
                  record.source_path,
                  record.error[0] ? record.error : "-");
    }
}

static void command_log_tail(uint32_t link_id, uint32_t requested)
{
    uint32_t write_pos = g_lua_log_write_pos;
    uint32_t count = (write_pos < LUA_ENGINE_LOG_RING_SIZE) ? write_pos : LUA_ENGINE_LOG_RING_SIZE;
    char response[WIFI_LUA_TX_MAX];
    size_t used = 0U;

    if ((requested > 0U) && (requested < count)) {
        count = requested;
    }
    if (count > WIFI_LUA_LOG_TAIL_MAX) {
        count = WIFI_LUA_LOG_TAIL_MAX;
    }
    used = (size_t)snprintf(response, sizeof(response), "OK LOG ");
    uint32_t start = write_pos - count;
    for (uint32_t i = 0U; (i < count) && (used < sizeof(response) - 4U); i++) {
        char ch = g_lua_log_ring[(start + i) % LUA_ENGINE_LOG_RING_SIZE];
        if (ch == '\r') {
            continue;
        }
        if (ch == '\n') {
            response[used++] = '\\';
            response[used++] = 'n';
        } else if ((unsigned char)ch < 0x20U) {
            response[used++] = '.';
        } else {
            response[used++] = ch;
        }
    }
    response[used++] = '\n';
    response[used] = '\0';
    (void)tx_enqueue(link_id, response);
}

static void command_ls(uint32_t link_id, char *args)
{
    char path[LUA_SCRIPT_PATH_SIZE];
    DIR dir;
    FILINFO info;
    FRESULT res;
    if (!lua_script_path_normalize_dir(args, path, sizeof(path), 1)) {
        tx_printf(link_id, "ERR PATH\n");
        return;
    }
    res = fs_sdnand_mount(1);
    if (res != FR_OK) {
        tx_printf(link_id, "ERR MOUNT res=%u\n", (unsigned)res);
        return;
    }
    res = f_opendir(&dir, path);
    if (res != FR_OK) {
        tx_printf(link_id, "ERR LS res=%u\n", (unsigned)res);
        return;
    }
    tx_printf(link_id, "OK LS %s\n", path);
    while (f_readdir(&dir, &info) == FR_OK && info.fname[0] != '\0') {
        tx_printf(link_id, "E %c %lu %s\n",
                  ((info.fattrib & AM_DIR) != 0U) ? 'd' : '-',
                  (unsigned long)info.fsize,
                  info.fname);
    }
    (void)f_closedir(&dir);
}

static void command_stat(uint32_t link_id, char *args)
{
    char path[LUA_SCRIPT_PATH_SIZE];
    FILINFO info;
    FRESULT res;
    if (!lua_script_path_normalize_dir(args, path, sizeof(path), 0)) {
        tx_printf(link_id, "ERR PATH\n");
        return;
    }
    res = fs_sdnand_mount(1);
    if (res != FR_OK) {
        tx_printf(link_id, "ERR MOUNT res=%u\n", (unsigned)res);
        return;
    }
    res = f_stat(path, &info);
    if (res != FR_OK) {
        tx_printf(link_id, "ERR STAT res=%u\n", (unsigned)res);
        return;
    }
    tx_printf(link_id, "OK STAT path=%s size=%lu attr=0x%02x\n",
              path, (unsigned long)info.fsize, (unsigned)info.fattrib);
}

static void command_run(uint32_t link_id, char *args)
{
    uint32_t timeout_ms = 0U;
    char normalized[LUA_SCRIPT_PATH_SIZE];
    char *token;
    args = trim_line(args);
    token = strstr(args, " timeout=");
    if (token != NULL) {
        *token = '\0';
        timeout_ms = parse_u32_or_default(token + 9, 0U);
        args = trim_line(args);
    }
    if ((args[0] == '\0') || !lua_script_path_normalize_file(args, normalized, sizeof(normalized))) {
        tx_printf(link_id, "ERR PATH\n");
        return;
    }
    if (lua_runtime_busy()) {
        tx_printf(link_id, "ERR BUSY\n");
        return;
    }
    if (s_upload.active != 0U) {
        tx_printf(link_id, "ERR BUSY upload\n");
        return;
    }
    UINT status = lua_service_run_file_ex(normalized, timeout_ms);
    tx_printf(link_id, "OK RUN status=%u path=%s timeout=%lu\n",
              (unsigned)status, normalized, (unsigned long)timeout_ms);
}

static void command_put(uint32_t link_id, char *args)
{
    char *path_arg;
    char *options;
    FILINFO info;
    FRESULT res;
    uint32_t size = 0U;
    uint32_t crc = 0U;

    if (s_upload.active != 0U) {
        tx_printf(link_id, "ERR BUSY upload\n");
        return;
    }
    if (lua_runtime_busy()) {
        tx_printf(link_id, "ERR BUSY lua\n");
        return;
    }
    if (!split_first_token(args, &path_arg, &options) ||
        !lua_script_path_normalize_file(path_arg, s_upload.target, sizeof(s_upload.target)) ||
        !parse_key_u32(options, "size=", &size) ||
        !parse_key_u32(options, "crc=", &crc) ||
        (size == 0U) ||
        (size > LUA_SCRIPT_UPLOAD_MAX_SIZE)) {
        tx_printf(link_id, "ERR USAGE\n");
        return;
    }
    if (snprintf(s_upload.temp, sizeof(s_upload.temp), "%s.part", s_upload.target) >=
        (int)sizeof(s_upload.temp)) {
        tx_printf(link_id, "ERR PATH_LONG\n");
        return;
    }
    res = fs_sdnand_mount(1);
    if (res != FR_OK) {
        tx_printf(link_id, "ERR MOUNT res=%u\n", (unsigned)res);
        return;
    }
    res = ensure_parent_dirs(s_upload.target);
    if (res != FR_OK) {
        tx_printf(link_id, "ERR MKDIR res=%u\n", (unsigned)res);
        return;
    }
    res = f_stat(s_upload.target, &info);
    s_upload.force = (uint8_t)has_force_option(options);
    if (res == FR_OK) {
        if ((info.fattrib & AM_DIR) != 0U) {
            tx_printf(link_id, "ERR TARGET_DIR\n");
            return;
        }
        if (s_upload.force == 0U) {
            tx_printf(link_id, "ERR EXISTS\n");
            return;
        }
    } else if ((res != FR_NO_FILE) && (res != FR_NO_PATH)) {
        tx_printf(link_id, "ERR STAT res=%u\n", (unsigned)res);
        return;
    }
    (void)f_unlink(s_upload.temp);
    res = f_open(&s_upload.file, s_upload.temp, FA_CREATE_ALWAYS | FA_WRITE);
    if (res != FR_OK) {
        tx_printf(link_id, "ERR OPEN res=%u\n", (unsigned)res);
        return;
    }
    s_upload.active = 1U;
    s_upload.link_id = link_id;
    s_upload.expected_size = size;
    s_upload.expected_crc = crc;
    s_upload.actual_crc = 0xFFFFFFFFUL;
    s_upload.received = 0U;
    s_upload.overflow_start = g_esp8266_transport_rx_overflow_count;
    s_upload.last_rx_ms = HAL_GetTick();
    tx_printf(link_id, "READY chunk=%u size=%lu\n",
              (unsigned)ESP8266_LUA_SERVICE_UPLOAD_CHUNK,
              (unsigned long)size);
}

static bool process_command(uint32_t link_id, char *cmd)
{
    if (strcmp(cmd, "PING") == 0) {
        tx_printf(link_id, "OK PONG\n");
        return true;
    }
    if (strcmp(cmd, "STATUS") == 0) {
        tx_printf(link_id,
                  "OK READY=%lu MODE=%lu CONN=%ld BAUD=%lu RX=%lu TX=%lu BAD=%lu PARSE=%lu UP=%lu UPE=%lu OF=%lu QFULL=%lu\n",
                  (unsigned long)g_esp8266_lua_service_ready,
                  (unsigned long)g_esp8266_lua_service_mode,
                  (long)g_esp8266_lua_service_active_link_id,
                  (unsigned long)g_esp8266_lua_service_uart_baudrate,
                  (unsigned long)g_esp8266_lua_service_rx_count,
                  (unsigned long)g_esp8266_lua_service_tx_count,
                  (unsigned long)g_esp8266_lua_service_bad_cmd_count,
                  (unsigned long)g_esp8266_lua_service_parse_error_count,
                  (unsigned long)g_esp8266_lua_service_upload_count,
                  (unsigned long)g_esp8266_lua_service_upload_error_count,
                  (unsigned long)g_esp8266_lua_service_rx_overflow_count,
                  (unsigned long)g_esp8266_lua_service_tx_queue_full_count);
        return true;
    }
    if (strcmp(cmd, "LUA:ROOTS") == 0) {
        command_roots(link_id);
        return true;
    }
    if (strncmp(cmd, "LUA:RUN ", 8U) == 0) {
        command_run(link_id, cmd + 8);
        return true;
    }
    if (strcmp(cmd, "LUA:STOP") == 0) {
        lua_service_request_stop();
        tx_printf(link_id, "OK STOP\n");
        return true;
    }
    if (strcmp(cmd, "LUA:STATUS") == 0) {
        command_lua_status(link_id);
        return true;
    }
    if (strcmp(cmd, "LUA:HISTORY") == 0) {
        command_history(link_id);
        return true;
    }
    if ((strcmp(cmd, "LUA:LOG TAIL") == 0) || (strncmp(cmd, "LUA:LOG TAIL ", 13U) == 0)) {
        command_log_tail(link_id, parse_u32_or_default(cmd + 12, 256U));
        return true;
    }
    if (strcmp(cmd, "LUA:LOG CLEAR") == 0) {
        lua_engine_log_clear();
        tx_printf(link_id, "OK LOG CLEAR\n");
        return true;
    }
    if ((strcmp(cmd, "LUA:LS") == 0) || (strncmp(cmd, "LUA:LS ", 7U) == 0)) {
        command_ls(link_id, cmd + 6);
        return true;
    }
    if (strncmp(cmd, "LUA:STAT ", 9U) == 0) {
        command_stat(link_id, cmd + 9);
        return true;
    }
    if (strncmp(cmd, "LUA:PUT ", 8U) == 0) {
        command_put(link_id, cmd + 8);
        return true;
    }
    return false;
}

static void handle_command_line(uint32_t link_id, char *line)
{
    char *cmd = trim_line(line);
    if (*cmd == '\0') {
        return;
    }
    copy_volatile_string(g_esp8266_lua_service_last_cmd,
                         sizeof(g_esp8266_lua_service_last_cmd),
                         cmd);
    g_esp8266_lua_service_rx_count++;
    if (!process_command(link_id, cmd)) {
        g_esp8266_lua_service_bad_cmd_count++;
        tx_printf(link_id, "ERR BAD_CMD\n");
    }
}

static void handle_ipd_payload(uint32_t link_id, const char *payload, uint32_t len)
{
    uint32_t offset = 0U;
    if ((g_esp8266_lua_service_active_link_id >= 0) &&
        ((uint32_t)g_esp8266_lua_service_active_link_id != link_id)) {
        if (link_id < 32U) {
            s_pending_close_mask |= (1UL << link_id);
        }
        return;
    }
    if (g_esp8266_lua_service_active_link_id < 0) {
        g_esp8266_lua_service_active_link_id = (int32_t)link_id;
        g_esp8266_lua_service_connection_state = 1U;
    }

    if (s_upload.active != 0U) {
        offset = upload_consume(link_id, (const uint8_t *)payload, len);
        if (offset >= len) {
            return;
        }
    }

    for (uint32_t i = offset; i < len; i++) {
        char ch = payload[i];
        if (ch == '\r') {
            continue;
        }
        if (ch == '\n') {
            s_rx_line[s_rx_line_len] = '\0';
            handle_command_line(link_id, s_rx_line);
            s_rx_line_len = 0U;
            s_rx_line[0] = '\0';
            continue;
        }
        if (s_rx_line_len >= (WIFI_LUA_RX_LINE_MAX - 1U)) {
            s_rx_line_len = 0U;
            s_rx_line[0] = '\0';
            g_esp8266_lua_service_bad_cmd_count++;
            tx_printf(link_id, "ERR BAD_CMD\n");
            continue;
        }
        s_rx_line[s_rx_line_len++] = ch;
    }
}

static void remember_at_error(const char *line)
{
    copy_volatile_string(g_esp8266_lua_service_last_at_error,
                         sizeof(g_esp8266_lua_service_last_at_error),
                         line);
}

static int parse_link_line(const char *line, const char *suffix)
{
    char *end;
    long link;
    size_t suffix_len;
    if ((line == NULL) || (suffix == NULL)) {
        return -1;
    }
    link = strtol(line, &end, 10);
    suffix_len = strlen(suffix);
    if ((end == line) || (link < 0) || (link > 4)) {
        return -1;
    }
    if ((strlen(end) >= suffix_len) && (strcmp(end, suffix) == 0)) {
        return (int)link;
    }
    return -1;
}

static void handle_unsolicited_line(const char *line)
{
    int link = parse_link_line(line, ",CONNECT");
    if (link >= 0) {
        if (g_esp8266_lua_service_active_link_id < 0) {
            g_esp8266_lua_service_active_link_id = link;
            g_esp8266_lua_service_connection_state = 1U;
            s_rx_line_len = 0U;
        } else if (g_esp8266_lua_service_active_link_id != link) {
            s_pending_close_mask |= (1UL << (uint32_t)link);
        }
        return;
    }
    link = parse_link_line(line, ",CLOSED");
    if (link >= 0) {
        if (g_esp8266_lua_service_active_link_id == link) {
            if (s_upload.active != 0U) {
                upload_abort((uint32_t)link, "DISCONNECT");
            }
            g_esp8266_lua_service_active_link_id = -1;
            g_esp8266_lua_service_connection_state = 0U;
            s_rx_line_len = 0U;
        }
        return;
    }
    if ((strcmp(line, "ERROR") == 0) || (strcmp(line, "FAIL") == 0) ||
        (strncmp(line, "busy", 4U) == 0)) {
        remember_at_error(line);
    }
}

static void dispatch_event(const esp8266_at_event_t *event)
{
    if (event == NULL) {
        return;
    }
    switch (event->type) {
    case ESP8266_AT_EVENT_LINE:
        handle_unsolicited_line(event->line);
        break;
    case ESP8266_AT_EVENT_IPD:
        if (event->payload_truncated != 0U) {
            g_esp8266_lua_service_parse_error_count++;
        }
        if (event->link_id >= 0) {
            handle_ipd_payload((uint32_t)event->link_id, event->payload, event->payload_len);
        }
        break;
    case ESP8266_AT_EVENT_PARSE_ERROR:
        g_esp8266_lua_service_parse_error_count++;
        break;
    default:
        break;
    }
}

static int poll_event(esp8266_at_event_t *event, uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    uint8_t byte;
    do {
        esp8266_transport_poll_rx_events();
        while (esp8266_transport_read_byte(&byte)) {
            if (esp8266_at_parser_feed(&s_parser, byte, event)) {
                return 1;
            }
        }
        tx_thread_sleep(1);
    } while ((HAL_GetTick() - start) < timeout_ms);
    return 0;
}

static esp8266_status_t wait_for_at_result(const char *token, uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    esp8266_at_event_t event;
    while ((HAL_GetTick() - start) < timeout_ms) {
        if (!poll_event(&event, 20U)) {
            continue;
        }
        if ((token != NULL) && (event.type == ESP8266_AT_EVENT_PROMPT) && (strcmp(token, ">") == 0)) {
            return ESP8266_OK;
        }
        if (event.type == ESP8266_AT_EVENT_LINE) {
            if ((token != NULL) && (strcmp(event.line, token) == 0)) {
                return ESP8266_OK;
            }
            if (((token == NULL) || (strcmp(token, "OK") == 0)) && (strcmp(event.line, "OK") == 0)) {
                return ESP8266_OK;
            }
            if ((strcmp(event.line, "ERROR") == 0) || (strcmp(event.line, "FAIL") == 0) ||
                (strncmp(event.line, "busy", 4U) == 0)) {
                remember_at_error(event.line);
                return ESP8266_ERROR;
            }
        }
        dispatch_event(&event);
    }
    return ESP8266_TIMEOUT;
}

static esp8266_status_t send_cmd_wait_ok(const char *cmd, uint32_t timeout_ms)
{
    esp8266_status_t status = esp8266_transport_send_cmd(cmd, timeout_ms);
    if (status != ESP8266_OK) {
        return status;
    }
    return wait_for_at_result("OK", timeout_ms);
}

static esp8266_status_t set_local_uart_baudrate(UART_HandleTypeDef *huart, uint32_t baudrate)
{
    if ((huart == NULL) || (baudrate == 0U)) {
        return ESP8266_INVALID_ARG;
    }
    if (HAL_UART_AbortReceive(huart) != HAL_OK) {
        return ESP8266_ERROR;
    }
    huart->Init.BaudRate = baudrate;
    if (HAL_UART_Init(huart) != HAL_OK) {
        return ESP8266_ERROR;
    }
    if (esp8266_transport_init(huart) != ESP8266_OK) {
        return ESP8266_ERROR;
    }
    if (esp8266_transport_start_rx() != ESP8266_OK) {
        return ESP8266_ERROR;
    }
    esp8266_at_parser_init(&s_parser);
    esp8266_transport_discard_rx();
    g_esp8266_lua_service_uart_baudrate = baudrate;
    return ESP8266_OK;
}

static esp8266_status_t switch_runtime_baudrate(UART_HandleTypeDef *huart, uint32_t baudrate)
{
    char cmd[64];
    if (huart->Init.BaudRate == baudrate) {
        g_esp8266_lua_service_uart_baudrate = baudrate;
        return ESP8266_OK;
    }
    int cmd_len = snprintf(cmd, sizeof(cmd), "AT+UART_CUR=%lu,8,1,0,0",
                           (unsigned long)baudrate);
    if ((cmd_len <= 0) || ((size_t)cmd_len >= sizeof(cmd))) {
        return ESP8266_ERROR;
    }
    esp8266_status_t status = send_cmd_wait_ok(cmd, 1000U);
    if (status != ESP8266_OK) {
        return status;
    }
    status = set_local_uart_baudrate(huart, baudrate);
    if (status != ESP8266_OK) {
        return status;
    }
    tx_thread_sleep(2U);
    return send_cmd_wait_ok("AT", 1000U);
}

static esp8266_status_t restore_startup_baudrate(UART_HandleTypeDef *huart,
                                                  uint32_t startup_baudrate)
{
    esp8266_status_t status = esp8266_hard_reset(500U);
    if (status != ESP8266_OK) {
        return status;
    }
    status = set_local_uart_baudrate(huart, startup_baudrate);
    if (status != ESP8266_OK) {
        return status;
    }
    tx_thread_sleep(2U);
    return send_cmd_wait_ok("AT", 1000U);
}

static esp8266_status_t tcp_send(uint32_t link_id, const char *response)
{
    char cmd[WIFI_LUA_CMD_MAX];
    uint32_t response_len;
    int cmd_len;
    if (response == NULL) {
        return ESP8266_INVALID_ARG;
    }
    response_len = (uint32_t)strlen(response);
    if (response_len == 0U) {
        return ESP8266_INVALID_ARG;
    }
    cmd_len = snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%lu,%lu",
                       (unsigned long)link_id,
                       (unsigned long)response_len);
    if ((cmd_len <= 0) || ((size_t)cmd_len >= sizeof(cmd))) {
        return ESP8266_ERROR;
    }
    esp8266_status_t status = esp8266_transport_send_cmd(cmd, 1000U);
    if (status != ESP8266_OK) {
        return status;
    }
    status = wait_for_at_result(">", 1200U);
    if (status != ESP8266_OK) {
        return status;
    }
    status = esp8266_transport_send_raw((const uint8_t *)response, response_len, 1000U);
    if (status != ESP8266_OK) {
        return status;
    }
    return wait_for_at_result("SEND OK", 2000U);
}

static void drain_tx_queue(void)
{
    wifi_lua_tx_item_t item;
    while (tx_dequeue(&item)) {
        g_esp8266_lua_service_last_send_status = tcp_send(item.link_id, item.data);
        if (g_esp8266_lua_service_last_send_status == ESP8266_OK) {
            g_esp8266_lua_service_tx_count++;
        } else {
            remember_at_error("CIPSEND failed");
            break;
        }
    }
}

static void close_link(uint32_t link_id)
{
    char cmd[WIFI_LUA_CMD_MAX];
    snprintf(cmd, sizeof(cmd), "AT+CIPCLOSE=%lu", (unsigned long)link_id);
    (void)send_cmd_wait_ok(cmd, 1000U);
}

static void drain_pending_closes(void)
{
    for (uint32_t link_id = 0U; link_id < 5U; link_id++) {
        uint32_t mask = (1UL << link_id);
        if ((s_pending_close_mask & mask) != 0U) {
            s_pending_close_mask &= ~mask;
            close_link(link_id);
        }
    }
}

static void check_upload_timeout(void)
{
    if ((s_upload.active != 0U) &&
        ((HAL_GetTick() - s_upload.last_rx_ms) > WIFI_LUA_UPLOAD_IDLE_TIMEOUT_MS)) {
        upload_abort(s_upload.link_id, "UPLOAD_TIMEOUT");
    }
}

static esp8266_status_t collect_cifsr(void)
{
    uint32_t start;
    size_t used = 0U;
    esp8266_at_event_t event;
    esp8266_status_t status = esp8266_transport_send_cmd("AT+CIFSR", 1000U);
    if (status != ESP8266_OK) {
        return status;
    }
    start = HAL_GetTick();
    while ((HAL_GetTick() - start) < 1500U) {
        if (!poll_event(&event, 20U)) {
            continue;
        }
        if (event.type == ESP8266_AT_EVENT_LINE) {
            if (strcmp(event.line, "OK") == 0) {
                return (used > 0U) ? ESP8266_OK : ESP8266_ERROR;
            }
            if ((strcmp(event.line, "ERROR") == 0) || (strcmp(event.line, "FAIL") == 0)) {
                remember_at_error(event.line);
                return ESP8266_ERROR;
            }
            int n = snprintf((char *)&g_esp8266_lua_service_ip_info[used],
                             sizeof(g_esp8266_lua_service_ip_info) - used,
                             "%s\n",
                             event.line);
            if (n > 0) {
                used += (size_t)n;
                if (used >= sizeof(g_esp8266_lua_service_ip_info)) {
                    used = sizeof(g_esp8266_lua_service_ip_info) - 1U;
                }
            }
        } else {
            dispatch_event(&event);
        }
    }
    return ESP8266_TIMEOUT;
}

static esp8266_status_t setup_softap_server(void)
{
    char cmd[WIFI_LUA_CMD_MAX];
    g_esp8266_lua_service_cwmode_status = send_cmd_wait_ok("AT+CWMODE=2", 2000U);
    if (g_esp8266_lua_service_cwmode_status != ESP8266_OK) {
        return g_esp8266_lua_service_cwmode_status;
    }
    snprintf(cmd, sizeof(cmd), "AT+CWSAP=\"%s\",\"%s\",%u,%u",
             ESP8266_LUA_SERVICE_AP_SSID,
             ESP8266_LUA_SERVICE_AP_PASSWORD,
             (unsigned int)ESP8266_LUA_SERVICE_AP_CHANNEL,
             (unsigned int)ESP8266_LUA_SERVICE_AP_ENCRYPTION);
    if (send_cmd_wait_ok(cmd, 3000U) != ESP8266_OK) {
        return ESP8266_ERROR;
    }
    g_esp8266_lua_service_cipmux_status = send_cmd_wait_ok("AT+CIPMUX=1", 1000U);
    if (g_esp8266_lua_service_cipmux_status != ESP8266_OK) {
        return g_esp8266_lua_service_cipmux_status;
    }
    snprintf(cmd, sizeof(cmd), "AT+CIPSERVER=1,%u", (unsigned int)ESP8266_LUA_SERVICE_PORT);
    g_esp8266_lua_service_cipserver_status = send_cmd_wait_ok(cmd, 1000U);
    if (g_esp8266_lua_service_cipserver_status != ESP8266_OK) {
        return g_esp8266_lua_service_cipserver_status;
    }
    g_esp8266_lua_service_cifsr_status = collect_cifsr();
    return g_esp8266_lua_service_cifsr_status;
}

static esp8266_status_t setup_sta_server(void)
{
    char cmd[WIFI_LUA_CMD_MAX];
    int cmd_len;
    if ((ESP8266_TCP_TEST_STA_SSID[0] == '\0') ||
        (ESP8266_TCP_TEST_STA_PASSWORD[0] == '\0')) {
        g_esp8266_lua_service_cwjap_status = ESP8266_INVALID_ARG;
        return ESP8266_INVALID_ARG;
    }
    g_esp8266_lua_service_cwmode_status = send_cmd_wait_ok("AT+CWMODE=1", 2000U);
    if (g_esp8266_lua_service_cwmode_status != ESP8266_OK) {
        return g_esp8266_lua_service_cwmode_status;
    }
    (void)send_cmd_wait_ok("AT+CWQAP", 2000U);
    cmd_len = snprintf(cmd, sizeof(cmd), "AT+CWJAP=\"%s\",\"%s\"",
                       ESP8266_TCP_TEST_STA_SSID,
                       ESP8266_TCP_TEST_STA_PASSWORD);
    if ((cmd_len <= 0) || ((size_t)cmd_len >= sizeof(cmd))) {
        g_esp8266_lua_service_cwjap_status = ESP8266_ERROR;
        return ESP8266_ERROR;
    }
    g_esp8266_lua_service_cwjap_status = send_cmd_wait_ok(cmd, 20000U);
    if (g_esp8266_lua_service_cwjap_status != ESP8266_OK) {
        return g_esp8266_lua_service_cwjap_status;
    }
    g_esp8266_lua_service_cipmux_status = send_cmd_wait_ok("AT+CIPMUX=1", 1000U);
    if (g_esp8266_lua_service_cipmux_status != ESP8266_OK) {
        return g_esp8266_lua_service_cipmux_status;
    }
    snprintf(cmd, sizeof(cmd), "AT+CIPSERVER=1,%u", (unsigned int)ESP8266_LUA_SERVICE_PORT);
    g_esp8266_lua_service_cipserver_status = send_cmd_wait_ok(cmd, 1000U);
    if (g_esp8266_lua_service_cipserver_status != ESP8266_OK) {
        return g_esp8266_lua_service_cipserver_status;
    }
    g_esp8266_lua_service_cifsr_status = collect_cifsr();
    return g_esp8266_lua_service_cifsr_status;
}

void esp8266_lua_service_run(UART_HandleTypeDef *huart)
{
    esp8266_at_event_t event;
    uint32_t startup_baudrate;

    reset_debug_state();
    startup_baudrate = huart->Init.BaudRate;
    g_esp8266_lua_service_uart_baudrate = startup_baudrate;

    g_esp8266_lua_service_phase = 1U;
    g_esp8266_lua_service_init_status = esp8266_init(huart);
    if (g_esp8266_lua_service_init_status != ESP8266_OK) {
        return;
    }
    g_esp8266_lua_service_phase = 2U;
    if (esp8266_transport_init(huart) != ESP8266_OK) {
        g_esp8266_lua_service_init_status = ESP8266_ERROR;
        return;
    }
    g_esp8266_lua_service_phase = 3U;
    if (esp8266_transport_start_rx() != ESP8266_OK) {
        g_esp8266_lua_service_init_status = ESP8266_ERROR;
        return;
    }
    esp8266_transport_discard_rx();

    g_esp8266_lua_service_phase = 4U;
    g_esp8266_lua_service_at_status = send_cmd_wait_ok("AT", 1000U);
    if ((g_esp8266_lua_service_at_status != ESP8266_OK) &&
        (ESP8266_UART_BAUDRATE != startup_baudrate)) {
        remember_at_error("AT startup baud retry");
        if (set_local_uart_baudrate(huart, ESP8266_UART_BAUDRATE) == ESP8266_OK) {
            tx_thread_sleep(2U);
            g_esp8266_lua_service_at_status = send_cmd_wait_ok("AT", 1000U);
        }
    }
    if (g_esp8266_lua_service_at_status != ESP8266_OK) {
        return;
    }
    g_esp8266_lua_service_phase = 5U;
    if (send_cmd_wait_ok("ATE0", 1000U) != ESP8266_OK) {
        return;
    }
    g_esp8266_lua_service_phase = 6U;
    if (switch_runtime_baudrate(huart, ESP8266_UART_BAUDRATE) != ESP8266_OK) {
        remember_at_error("UART baud switch failed");
        if (restore_startup_baudrate(huart, startup_baudrate) != ESP8266_OK) {
            return;
        }
        (void)send_cmd_wait_ok("ATE0", 1000U);
    }

    if (ESP8266_TCP_TEST_MODE == ESP8266_LUA_SERVICE_MODE_STA) {
        g_esp8266_lua_service_phase = 7U;
        if (setup_sta_server() != ESP8266_OK) {
            return;
        }
    } else if (ESP8266_TCP_TEST_MODE == ESP8266_LUA_SERVICE_MODE_AP) {
        g_esp8266_lua_service_phase = 8U;
        if (setup_softap_server() != ESP8266_OK) {
            return;
        }
    } else {
        g_esp8266_lua_service_cwmode_status = ESP8266_INVALID_ARG;
        return;
    }

    g_esp8266_lua_service_phase = 9U;
    g_esp8266_lua_service_ready = 1U;
    g_esp8266_lua_service_loop_running = 1U;
    while (1) {
        while (poll_event(&event, 5U)) {
            dispatch_event(&event);
            drain_tx_queue();
            drain_pending_closes();
            check_upload_timeout();
            g_esp8266_lua_service_rx_overflow_count = g_esp8266_transport_rx_overflow_count;
            g_esp8266_lua_service_uart_error_count = g_esp8266_transport_uart_error_count;
        }
        drain_tx_queue();
        drain_pending_closes();
        check_upload_timeout();
        g_esp8266_lua_service_rx_overflow_count = g_esp8266_transport_rx_overflow_count;
        g_esp8266_lua_service_uart_error_count = g_esp8266_transport_uart_error_count;
        tx_thread_sleep(1);
    }
}
