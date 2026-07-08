#include "aiwb2_lua_service.h"

#include "aiwb2_at_parser.h"
#include "aiwb2_rc.h"
#include "aiwb2_transport.h"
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
#define WIFI_LUA_TX_QUEUE_DEPTH 16U
#define WIFI_LUA_TX_MAX        256U
#define WIFI_LUA_LOG_TAIL_MAX  384U
#define WIFI_LUA_UPLOAD_IDLE_TIMEOUT_MS 10000U
#define WIFI_LUA_INIT_RETRY_DELAY_TICKS 500U
#define WIFI_LUA_TX_PROMPT_TIMEOUT_MS   3000U
#define WIFI_LUA_TX_OK_TIMEOUT_MS       3000U

#ifndef AIWB2_UART_BAUDRATE
#define AIWB2_UART_BAUDRATE 115200U
#endif

#ifndef AIWB2_STARTUP_BAUDRATE
#define AIWB2_STARTUP_BAUDRATE 115200U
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

volatile uint32_t g_aiwb2_lua_service_ready;
volatile uint32_t g_aiwb2_lua_service_loop_running;
volatile uint32_t g_aiwb2_lua_service_rx_count;
volatile uint32_t g_aiwb2_lua_service_tx_count;
volatile uint32_t g_aiwb2_lua_service_bad_cmd_count;
volatile uint32_t g_aiwb2_lua_service_parse_error_count;
volatile uint32_t g_aiwb2_lua_service_upload_count;
volatile uint32_t g_aiwb2_lua_service_upload_error_count;
volatile uint32_t g_aiwb2_lua_service_rx_overflow_count;
volatile uint32_t g_aiwb2_lua_service_tx_queue_full_count;
volatile uint32_t g_aiwb2_lua_service_uart_error_count;
volatile uint32_t g_aiwb2_lua_service_uart_baudrate;
volatile uint32_t g_aiwb2_lua_service_mode;
volatile uint32_t g_aiwb2_lua_service_phase;
volatile uint32_t g_aiwb2_lua_service_init_attempt;
volatile uint32_t g_aiwb2_lua_service_at_retry_count;
volatile uint32_t g_aiwb2_lua_service_connection_state;
volatile aiwb2_status_t g_aiwb2_lua_service_init_status;
volatile aiwb2_status_t g_aiwb2_lua_service_at_status;
volatile aiwb2_status_t g_aiwb2_lua_service_cwmode_status;
volatile aiwb2_status_t g_aiwb2_lua_service_cwjap_status;
volatile aiwb2_status_t g_aiwb2_lua_service_cipmux_status;
volatile aiwb2_status_t g_aiwb2_lua_service_cipserver_status;
volatile aiwb2_status_t g_aiwb2_lua_service_cifsr_status;
volatile aiwb2_status_t g_aiwb2_lua_service_last_send_status;
volatile int32_t g_aiwb2_lua_service_active_link_id;
volatile char g_aiwb2_lua_service_last_cmd[160];
volatile char g_aiwb2_lua_service_last_response[256];
volatile char g_aiwb2_lua_service_last_at_error[160];
volatile char g_aiwb2_lua_service_ip_info[160];
volatile char g_aiwb2_lua_service_sta_ip[16];

static aiwb2_at_parser_t s_parser;
static volatile uint32_t s_wifi_got_ip;
/* Set once AT+SOCKET=3,<port> succeeds; the listening socket survives the
 * setup retry loop, so a second create attempt would fail with ERROR. */
static uint32_t s_socket_server_created;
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
    g_aiwb2_lua_service_ready = 0U;
    g_aiwb2_lua_service_loop_running = 0U;
    g_aiwb2_lua_service_rx_count = 0U;
    g_aiwb2_lua_service_tx_count = 0U;
    g_aiwb2_lua_service_bad_cmd_count = 0U;
    g_aiwb2_lua_service_parse_error_count = 0U;
    g_aiwb2_lua_service_upload_count = 0U;
    g_aiwb2_lua_service_upload_error_count = 0U;
    g_aiwb2_lua_service_rx_overflow_count = 0U;
    g_aiwb2_lua_service_tx_queue_full_count = 0U;
    g_aiwb2_lua_service_uart_error_count = 0U;
    g_aiwb2_lua_service_uart_baudrate = 0U;
    g_aiwb2_lua_service_mode = AIWB2_TCP_TEST_MODE;
    g_aiwb2_lua_service_phase = 0U;
    g_aiwb2_lua_service_init_attempt = 0U;
    g_aiwb2_lua_service_at_retry_count = 0U;
    g_aiwb2_lua_service_connection_state = 0U;
    g_aiwb2_lua_service_init_status = AIWB2_TIMEOUT;
    g_aiwb2_lua_service_at_status = AIWB2_TIMEOUT;
    g_aiwb2_lua_service_cwmode_status = AIWB2_TIMEOUT;
    g_aiwb2_lua_service_cwjap_status = AIWB2_TIMEOUT;
    g_aiwb2_lua_service_cipmux_status = AIWB2_TIMEOUT;
    g_aiwb2_lua_service_cipserver_status = AIWB2_TIMEOUT;
    g_aiwb2_lua_service_cifsr_status = AIWB2_TIMEOUT;
    g_aiwb2_lua_service_last_send_status = AIWB2_TIMEOUT;
    g_aiwb2_lua_service_active_link_id = -1;
    memset((void *)g_aiwb2_lua_service_last_cmd, 0, sizeof(g_aiwb2_lua_service_last_cmd));
    memset((void *)g_aiwb2_lua_service_last_response, 0, sizeof(g_aiwb2_lua_service_last_response));
    memset((void *)g_aiwb2_lua_service_last_at_error, 0, sizeof(g_aiwb2_lua_service_last_at_error));
    memset((void *)g_aiwb2_lua_service_ip_info, 0, sizeof(g_aiwb2_lua_service_ip_info));
    memset((void *)g_aiwb2_lua_service_sta_ip, 0, sizeof(g_aiwb2_lua_service_sta_ip));
    aiwb2_at_parser_init(&s_parser);
    s_wifi_got_ip = 0U;
    s_socket_server_created = 0U;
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
    copy_volatile_string(g_aiwb2_lua_service_last_response,
                         sizeof(g_aiwb2_lua_service_last_response),
                         response);
}

static bool tx_enqueue(uint32_t link_id, const char *response)
{
    uint32_t next = s_tx_head + 1U;
    if (next >= WIFI_LUA_TX_QUEUE_DEPTH) {
        next = 0U;
    }
    if (next == s_tx_tail) {
        g_aiwb2_lua_service_tx_queue_full_count++;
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
    g_aiwb2_lua_service_upload_error_count++;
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
        g_aiwb2_lua_service_upload_error_count++;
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
        g_aiwb2_lua_service_upload_error_count++;
        return;
    }
    g_aiwb2_lua_service_upload_count++;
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

        if (want > AIWB2_LUA_SERVICE_UPLOAD_CHUNK) {
            want = AIWB2_LUA_SERVICE_UPLOAD_CHUNK;
        }
        if (g_aiwb2_transport_rx_overflow_count != s_upload.overflow_start) {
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
                  (unsigned)AIWB2_LUA_SERVICE_UPLOAD_CHUNK);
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
    s_upload.overflow_start = g_aiwb2_transport_rx_overflow_count;
    s_upload.last_rx_ms = HAL_GetTick();
    tx_printf(link_id, "READY chunk=%u size=%lu\n",
              (unsigned)AIWB2_LUA_SERVICE_UPLOAD_CHUNK,
              (unsigned long)size);
}

/* aiwb2_rc reply sink: RC lines carry no trailing newline; add it here so
 * RC responses ride the same TX queue as every other command. */
static void rc_reply_sink(uint32_t link_id, const char *line)
{
    tx_printf(link_id, "%s\n", line);
}

static bool process_command(uint32_t link_id, char *cmd)
{
    if (strcmp(cmd, "PING") == 0) {
        tx_printf(link_id, "OK PONG\n");
        return true;
    }
    /* RC:* — host remote-control protocol (HostUI). See aiwb2_rc.h. */
    if (strncmp(cmd, "RC:", 3U) == 0) {
        return aiwb2_rc_process(link_id, cmd, rc_reply_sink);
    }
    if (strcmp(cmd, "STATUS") == 0) {
        tx_printf(link_id,
                  "OK READY=%lu MODE=%lu CONN=%ld BAUD=%lu RX=%lu TX=%lu BAD=%lu PARSE=%lu UP=%lu UPE=%lu OF=%lu QFULL=%lu\n",
                  (unsigned long)g_aiwb2_lua_service_ready,
                  (unsigned long)g_aiwb2_lua_service_mode,
                  (long)g_aiwb2_lua_service_active_link_id,
                  (unsigned long)g_aiwb2_lua_service_uart_baudrate,
                  (unsigned long)g_aiwb2_lua_service_rx_count,
                  (unsigned long)g_aiwb2_lua_service_tx_count,
                  (unsigned long)g_aiwb2_lua_service_bad_cmd_count,
                  (unsigned long)g_aiwb2_lua_service_parse_error_count,
                  (unsigned long)g_aiwb2_lua_service_upload_count,
                  (unsigned long)g_aiwb2_lua_service_upload_error_count,
                  (unsigned long)g_aiwb2_lua_service_rx_overflow_count,
                  (unsigned long)g_aiwb2_lua_service_tx_queue_full_count);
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
    copy_volatile_string(g_aiwb2_lua_service_last_cmd,
                         sizeof(g_aiwb2_lua_service_last_cmd),
                         cmd);
    g_aiwb2_lua_service_rx_count++;
    if (!process_command(link_id, cmd)) {
        g_aiwb2_lua_service_bad_cmd_count++;
        tx_printf(link_id, "ERR BAD_CMD\n");
    }
}

static void handle_ipd_payload(uint32_t link_id, const char *payload, uint32_t len)
{
    uint32_t offset = 0U;
    if ((g_aiwb2_lua_service_active_link_id >= 0) &&
        ((uint32_t)g_aiwb2_lua_service_active_link_id != link_id)) {
        /* Adopt the newest client. PC tools open a fresh connection per
         * session, and the old link's SocketDisconnect often arrives later
         * than the new link's first data - rejecting the newcomer (the old
         * policy) then locks the tool out until the stale event lands.
         * Deliberately NO AT+SOCKETDEL of the old link here: the module
         * recycles ConIDs, so a delayed delete regularly killed the fresh
         * connection that had just inherited the old number (observed as
         * random '<CLOSED>' on fast reconnects). Dead links are reclaimed
         * by the module itself. */
        if (s_upload.active != 0U) {
            upload_abort((uint32_t)g_aiwb2_lua_service_active_link_id, "REPLACED");
        }
        s_rx_line_len = 0U;
    }
    if (g_aiwb2_lua_service_active_link_id != (int32_t)link_id) {
        g_aiwb2_lua_service_active_link_id = (int32_t)link_id;
        g_aiwb2_lua_service_connection_state = 1U;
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
            g_aiwb2_lua_service_bad_cmd_count++;
            tx_printf(link_id, "ERR BAD_CMD\n");
            continue;
        }
        s_rx_line[s_rx_line_len++] = ch;
    }
}

static void remember_at_error(const char *line)
{
    copy_volatile_string(g_aiwb2_lua_service_last_at_error,
                         sizeof(g_aiwb2_lua_service_last_at_error),
                         line);
}

/* Parse "+EVENT:<name>,<ConID>..." and return ConID, or -1 when no match. */
static int parse_event_link(const char *line, const char *prefix)
{
    char *end;
    long link;
    size_t prefix_len;
    if ((line == NULL) || (prefix == NULL)) {
        return -1;
    }
    prefix_len = strlen(prefix);
    if (strncmp(line, prefix, prefix_len) != 0) {
        return -1;
    }
    link = strtol(&line[prefix_len], &end, 10);
    if ((end == &line[prefix_len]) || (link < 0) || (link > 63)) {
        return -1;
    }
    return (int)link;
}

static void handle_unsolicited_line(const char *line)
{
    if (strcmp(line, "+EVENT:WIFI_GOT_IP") == 0) {
        s_wifi_got_ip = 1U;
        return;
    }
    if (strcmp(line, "+EVENT:WIFI_DISCONNECT") == 0) {
        s_wifi_got_ip = 0U;
        g_aiwb2_lua_service_sta_ip[0] = '\0';
        return;
    }
    int link = parse_event_link(line, "+EVENT:SocketSeed,");
    if (link >= 0) {
        if (g_aiwb2_lua_service_active_link_id < 0) {
            g_aiwb2_lua_service_active_link_id = link;
            g_aiwb2_lua_service_connection_state = 1U;
            s_rx_line_len = 0U;
        }
        /* When another link is active, leave the new seed alone: adoption
         * happens on its first data line (see handle_ipd_payload), so a
         * reconnecting tool is not locked out by a stale active link. */
        return;
    }
    link = parse_event_link(line, "+EVENT:SocketDisconnect,");
    if (link < 0) {
        /* The vendor manual also spells this event "SocketDissconnect". */
        link = parse_event_link(line, "+EVENT:SocketDissconnect,");
    }
    if (link >= 0) {
        if (g_aiwb2_lua_service_active_link_id == link) {
            if (s_upload.active != 0U) {
                upload_abort((uint32_t)link, "DISCONNECT");
            }
            g_aiwb2_lua_service_active_link_id = -1;
            g_aiwb2_lua_service_connection_state = 0U;
            s_rx_line_len = 0U;
        }
        return;
    }
    if ((strcmp(line, "ERROR") == 0) || (strcmp(line, "FAIL") == 0) ||
        (strncmp(line, "busy", 4U) == 0) ||
        (strncmp(line, "Unknown cmd", 11U) == 0)) {
        remember_at_error(line);
    }
}

static void dispatch_event(const aiwb2_at_event_t *event)
{
    if (event == NULL) {
        return;
    }
    switch (event->type) {
    case AIWB2_AT_EVENT_LINE:
        handle_unsolicited_line(event->line);
        break;
    case AIWB2_AT_EVENT_IPD:
        if (event->payload_truncated != 0U) {
            g_aiwb2_lua_service_parse_error_count++;
        }
        if (event->link_id >= 0) {
            handle_ipd_payload((uint32_t)event->link_id, event->payload, event->payload_len);
        }
        break;
    case AIWB2_AT_EVENT_PARSE_ERROR:
        g_aiwb2_lua_service_parse_error_count++;
        break;
    default:
        break;
    }
}

static int poll_event(aiwb2_at_event_t *event, uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    uint8_t byte;
    do {
        aiwb2_transport_poll_rx_events();
        while (aiwb2_transport_read_byte(&byte)) {
            if (aiwb2_at_parser_feed(&s_parser, byte, event)) {
                return 1;
            }
        }
        tx_thread_sleep(1);
    } while ((HAL_GetTick() - start) < timeout_ms);
    return 0;
}

static aiwb2_status_t wait_for_at_result(const char *token, uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    aiwb2_at_event_t event;
    while ((HAL_GetTick() - start) < timeout_ms) {
        if (!poll_event(&event, 20U)) {
            continue;
        }
        if ((token != NULL) && (event.type == AIWB2_AT_EVENT_PROMPT) && (strcmp(token, ">") == 0)) {
            return AIWB2_OK;
        }
        if (event.type == AIWB2_AT_EVENT_LINE) {
            if ((token != NULL) && (strcmp(event.line, token) == 0)) {
                return AIWB2_OK;
            }
            if (((token == NULL) || (strcmp(token, "OK") == 0)) && (strcmp(event.line, "OK") == 0)) {
                return AIWB2_OK;
            }
            /* Combo-AT failure detail arrives as "+<CMD>:<errno>" right
             * before the ERROR line; keep it for diagnostics. */
            if ((event.line[0] == '+') && (strncmp(event.line, "+EVENT:", 7U) != 0)) {
                remember_at_error(event.line);
                continue;
            }
            if ((strcmp(event.line, "ERROR") == 0) || (strcmp(event.line, "FAIL") == 0) ||
                (strncmp(event.line, "busy", 4U) == 0) ||
                (strncmp(event.line, "[Busy]", 6U) == 0) ||
                (strncmp(event.line, "Unknown cmd", 11U) == 0)) {
                remember_at_error(event.line);
                return AIWB2_ERROR;
            }
        }
        dispatch_event(&event);
    }
    return AIWB2_TIMEOUT;
}

static aiwb2_status_t send_cmd_wait_ok(const char *cmd, uint32_t timeout_ms)
{
    copy_volatile_string(g_aiwb2_lua_service_last_cmd,
                         sizeof(g_aiwb2_lua_service_last_cmd),
                         cmd);
    aiwb2_status_t status = aiwb2_transport_send_cmd(cmd, timeout_ms);
    if (status != AIWB2_OK) {
        return status;
    }
    return wait_for_at_result("OK", timeout_ms);
}

static aiwb2_status_t blocking_at_probe(UART_HandleTypeDef *huart, uint32_t timeout_ms)
{
    static const uint8_t cmd[] = {'A', 'T', '\r', '\n'};
    char response[sizeof(g_aiwb2_lua_service_last_response)];
    uint32_t start;
    size_t used = 0U;
    uint8_t ch;

    if (huart == NULL) {
        return AIWB2_INVALID_ARG;
    }

    memset(response, 0, sizeof(response));
    (void)HAL_UART_AbortReceive(huart);
    __HAL_UART_SEND_REQ(huart, UART_RXDATA_FLUSH_REQUEST);
    __HAL_UART_CLEAR_FLAG(huart,
                          UART_CLEAR_PEF | UART_CLEAR_FEF | UART_CLEAR_NEF |
                          UART_CLEAR_OREF | UART_CLEAR_IDLEF | UART_CLEAR_RTOF);
    huart->ErrorCode = HAL_UART_ERROR_NONE;

    if (HAL_UART_Transmit(huart, (uint8_t *)cmd, sizeof(cmd), 100U) != HAL_OK) {
        remember_at_error("AT blocking TX failed");
        return AIWB2_ERROR;
    }

    start = HAL_GetTick();
    while ((HAL_GetTick() - start) < timeout_ms) {
        if (HAL_UART_Receive(huart, &ch, 1U, 10U) != HAL_OK) {
            continue;
        }
        if (used < (sizeof(response) - 1U)) {
            response[used++] = (char)ch;
            response[used] = '\0';
            copy_volatile_string(g_aiwb2_lua_service_last_response,
                                 sizeof(g_aiwb2_lua_service_last_response),
                                 response);
        }
        if (strstr(response, "OK") != NULL) {
            return AIWB2_OK;
        }
    }

    if (used == 0U) {
        copy_volatile_string(g_aiwb2_lua_service_last_response,
                             sizeof(g_aiwb2_lua_service_last_response),
                             "<no uart bytes>");
    }
    return AIWB2_TIMEOUT;
}

static aiwb2_status_t set_local_uart_baudrate(UART_HandleTypeDef *huart, uint32_t baudrate)
{
    if ((huart == NULL) || (baudrate == 0U)) {
        return AIWB2_INVALID_ARG;
    }
    if (HAL_UART_AbortReceive(huart) != HAL_OK) {
        return AIWB2_ERROR;
    }
    huart->Init.BaudRate = baudrate;
    if (HAL_UART_Init(huart) != HAL_OK) {
        return AIWB2_ERROR;
    }
    if (aiwb2_transport_init(huart) != AIWB2_OK) {
        return AIWB2_ERROR;
    }
    if (aiwb2_transport_start_rx() != AIWB2_OK) {
        return AIWB2_ERROR;
    }
    aiwb2_at_parser_init(&s_parser);
    aiwb2_transport_discard_rx();
    g_aiwb2_lua_service_uart_baudrate = baudrate;
    return AIWB2_OK;
}

static aiwb2_status_t reinit_uart_baudrate(UART_HandleTypeDef *huart, uint32_t baudrate)
{
    if ((huart == NULL) || (baudrate == 0U)) {
        return AIWB2_INVALID_ARG;
    }
    (void)HAL_UART_AbortReceive(huart);
    if (huart->Init.BaudRate == baudrate) {
        g_aiwb2_lua_service_uart_baudrate = baudrate;
        return AIWB2_OK;
    }
    huart->Init.BaudRate = baudrate;
    if (HAL_UART_Init(huart) != HAL_OK) {
        return AIWB2_ERROR;
    }
    g_aiwb2_lua_service_uart_baudrate = baudrate;
    return AIWB2_OK;
}

static aiwb2_status_t switch_runtime_baudrate(UART_HandleTypeDef *huart, uint32_t baudrate)
{
    char cmd[64];
    if (huart->Init.BaudRate == baudrate) {
        g_aiwb2_lua_service_uart_baudrate = baudrate;
        return AIWB2_OK;
    }
    /* Combo-AT: AT+UARTCFG=<baud>,<databits>,<stopbits>,<parity> */
    int cmd_len = snprintf(cmd, sizeof(cmd), "AT+UARTCFG=%lu,8,1,0",
                           (unsigned long)baudrate);
    if ((cmd_len <= 0) || ((size_t)cmd_len >= sizeof(cmd))) {
        return AIWB2_ERROR;
    }
    aiwb2_status_t status = send_cmd_wait_ok(cmd, 1000U);
    if (status != AIWB2_OK) {
        return status;
    }
    status = set_local_uart_baudrate(huart, baudrate);
    if (status != AIWB2_OK) {
        return status;
    }
    tx_thread_sleep(2U);
    return send_cmd_wait_ok("AT", 1000U);
}

static aiwb2_status_t restore_startup_baudrate(UART_HandleTypeDef *huart,
                                                  uint32_t startup_baudrate)
{
    aiwb2_status_t status = aiwb2_hard_reset(AIWB2_BOOT_WAIT_MS);
    if (status != AIWB2_OK) {
        return status;
    }
    status = set_local_uart_baudrate(huart, startup_baudrate);
    if (status != AIWB2_OK) {
        return status;
    }
    tx_thread_sleep(2U);
    return send_cmd_wait_ok("AT", 1000U);
}

static aiwb2_status_t tcp_send(uint32_t link_id, const char *response)
{
    char cmd[WIFI_LUA_CMD_MAX];
    uint32_t response_len;
    int cmd_len;
    if (response == NULL) {
        return AIWB2_INVALID_ARG;
    }
    response_len = (uint32_t)strlen(response);
    if (response_len == 0U) {
        return AIWB2_INVALID_ARG;
    }
    /* Combo-AT long data mode: '>' prompt, then raw payload, then OK. */
    cmd_len = snprintf(cmd, sizeof(cmd), "AT+SOCKETSEND=%lu,%lu",
                       (unsigned long)link_id,
                       (unsigned long)response_len);
    if ((cmd_len <= 0) || ((size_t)cmd_len >= sizeof(cmd))) {
        return AIWB2_ERROR;
    }
    aiwb2_status_t status = aiwb2_transport_send_cmd(cmd, 1000U);
    if (status != AIWB2_OK) {
        return status;
    }
    /* Once the command line is out, the module is committed to consuming
     * exactly response_len bytes after it emits '>'. Bailing out here on a
     * late/lost prompt (or on a stale ERROR line from a previous exchange)
     * leaves that data phase open, and the module then swallows our NEXT AT
     * command as socket payload - observed 2026-07-08 as the literal text
     * "AT+SOCKETSEND=10,85" arriving at the PC as TCP data, after which the
     * command channel never resyncs. So whatever the prompt wait returns,
     * always transmit the promised bytes: the module buffers payload that
     * arrives before '>', and if the command really was rejected the text
     * degrades into harmless "Unknown cmd" lines instead of desync. */
    status = wait_for_at_result(">", WIFI_LUA_TX_PROMPT_TIMEOUT_MS);
    if (status != AIWB2_OK) {
        remember_at_error((status == AIWB2_ERROR)
                              ? "SOCKETSEND rejected; padding data phase"
                              : "SOCKETSEND prompt late; sending anyway");
    }
    status = aiwb2_transport_send_raw((const uint8_t *)response, response_len, 1000U);
    if (status != AIWB2_OK) {
        return status;
    }
    return wait_for_at_result("OK", WIFI_LUA_TX_OK_TIMEOUT_MS);
}

static void drain_tx_queue(void)
{
    wifi_lua_tx_item_t item;
    while (tx_dequeue(&item)) {
        /* Drop responses addressed to a link that is no longer the active
         * client (disconnected or replaced): SOCKETSEND to a dead ConID is
         * the main source of ERROR rejects, which force the padded data
         * phase in tcp_send. */
        if ((g_aiwb2_lua_service_active_link_id < 0) ||
            ((uint32_t)g_aiwb2_lua_service_active_link_id != item.link_id)) {
            continue;
        }
        g_aiwb2_lua_service_last_send_status = tcp_send(item.link_id, item.data);
        if (g_aiwb2_lua_service_last_send_status == AIWB2_OK) {
            g_aiwb2_lua_service_tx_count++;
        } else {
            remember_at_error("SOCKETSEND failed");
            break;
        }
    }
}

static void close_link(uint32_t link_id)
{
    char cmd[WIFI_LUA_CMD_MAX];
    snprintf(cmd, sizeof(cmd), "AT+SOCKETDEL=%lu", (unsigned long)link_id);
    (void)send_cmd_wait_ok(cmd, 1000U);
}

static void drain_pending_closes(void)
{
    for (uint32_t link_id = 0U; link_id < 32U; link_id++) {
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

/* Extract the first dotted-quad token from a comma-separated info line
 * (STAINFO/WAP replies put the module IP before the gateway) and keep it in
 * g_aiwb2_lua_service_sta_ip for the UI status label. */
static bool capture_sta_ip_from_line(const char *line)
{
    const char *p = line;
    while (*p != '\0') {
        while ((*p == ',') || (*p == ' ')) {
            p++;
        }
        const char *tok = p;
        while ((*p != '\0') && (*p != ',')) {
            p++;
        }
        size_t tok_len = (size_t)(p - tok);
        if ((tok_len >= 7U) && (tok_len <= 15U)) {
            uint32_t dots = 0U;
            uint32_t digits = 0U;
            bool valid = true;
            for (size_t i = 0U; i < tok_len; i++) {
                if (tok[i] == '.') {
                    dots++;
                } else if ((tok[i] >= '0') && (tok[i] <= '9')) {
                    digits++;
                } else {
                    valid = false;
                    break;
                }
            }
            if (valid && (dots == 3U) && (digits == (tok_len - 3U))) {
                memcpy((char *)g_aiwb2_lua_service_sta_ip, tok, tok_len);
                ((char *)g_aiwb2_lua_service_sta_ip)[tok_len] = '\0';
                return true;
            }
        }
    }
    return false;
}

static aiwb2_status_t collect_ip_info(const char *query_cmd)
{
    uint32_t start;
    size_t used = 0U;
    aiwb2_at_event_t event;
    aiwb2_status_t status = aiwb2_transport_send_cmd(query_cmd, 1000U);
    if (status != AIWB2_OK) {
        return status;
    }
    start = HAL_GetTick();
    while ((HAL_GetTick() - start) < 1500U) {
        if (!poll_event(&event, 20U)) {
            continue;
        }
        if (event.type == AIWB2_AT_EVENT_LINE) {
            if (strcmp(event.line, "OK") == 0) {
                return (used > 0U) ? AIWB2_OK : AIWB2_ERROR;
            }
            if ((strcmp(event.line, "ERROR") == 0) || (strcmp(event.line, "FAIL") == 0)) {
                remember_at_error(event.line);
                return AIWB2_ERROR;
            }
            if (g_aiwb2_lua_service_sta_ip[0] == '\0') {
                (void)capture_sta_ip_from_line(event.line);
            }
            int n = snprintf((char *)&g_aiwb2_lua_service_ip_info[used],
                             sizeof(g_aiwb2_lua_service_ip_info) - used,
                             "%s\n",
                             event.line);
            if (n > 0) {
                used += (size_t)n;
                if (used >= sizeof(g_aiwb2_lua_service_ip_info)) {
                    used = sizeof(g_aiwb2_lua_service_ip_info) - 1U;
                }
            }
        } else {
            dispatch_event(&event);
        }
    }
    return AIWB2_TIMEOUT;
}

/* Scan "AT+SOCKET?" output for a TCPServer already listening on our port
 * (a leftover from a previous MCU run: the module is not always power-cycled,
 * so the old listening socket survives and a fresh bind fails with 104). */
static int socket_server_already_listening(void)
{
    char port_field[16];
    uint32_t start;
    aiwb2_at_event_t event;
    int found = 0;
    (void)snprintf(port_field, sizeof(port_field), ",%u,", (unsigned int)AIWB2_LUA_SERVICE_PORT);
    if (aiwb2_transport_send_cmd("AT+SOCKET?", 1000U) != AIWB2_OK) {
        return 0;
    }
    start = HAL_GetTick();
    while ((HAL_GetTick() - start) < 2000U) {
        if (!poll_event(&event, 20U)) {
            continue;
        }
        if (event.type != AIWB2_AT_EVENT_LINE) {
            dispatch_event(&event);
            continue;
        }
        if (strcmp(event.line, "OK") == 0) {
            break;
        }
        if (strcmp(event.line, "ERROR") == 0) {
            break;
        }
        /* Entry format: <ConID>,<type>,<status>,... ; type 3 = TCPServer.
         * Match ",3," right after the ConID and our listen port anywhere. */
        {
            const char *type_pos = strchr(event.line, ',');
            if ((type_pos != NULL) && (strncmp(type_pos, ",3,", 3U) == 0) &&
                (strstr(event.line, port_field) != NULL)) {
                found = 1;
            }
        }
    }
    return found;
}

/* Pump parser events until +EVENT:WIFI_GOT_IP is seen (or already latched). */
static aiwb2_status_t wait_wifi_got_ip(uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    aiwb2_at_event_t event;
    while (s_wifi_got_ip == 0U) {
        if ((HAL_GetTick() - start) >= timeout_ms) {
            return AIWB2_TIMEOUT;
        }
        if (poll_event(&event, 20U)) {
            dispatch_event(&event);
        }
    }
    return AIWB2_OK;
}

/* Shared tail: active receive mode + TCP server + IP report. */
static aiwb2_status_t setup_socket_server(const char *ip_query_cmd)
{
    char cmd[WIFI_LUA_CMD_MAX];
    g_aiwb2_lua_service_cipmux_status = send_cmd_wait_ok("AT+SOCKETRECVCFG=1", 3000U);
    if (g_aiwb2_lua_service_cipmux_status != AIWB2_OK) {
        return g_aiwb2_lua_service_cipmux_status;
    }
    if ((s_socket_server_created == 0U) && socket_server_already_listening()) {
        s_socket_server_created = 1U;
    }
    if (s_socket_server_created == 0U) {
        snprintf(cmd, sizeof(cmd), "AT+SOCKET=3,%u", (unsigned int)AIWB2_LUA_SERVICE_PORT);
        g_aiwb2_lua_service_cipserver_status = send_cmd_wait_ok(cmd, 3000U);
        if (g_aiwb2_lua_service_cipserver_status != AIWB2_OK) {
            return g_aiwb2_lua_service_cipserver_status;
        }
        s_socket_server_created = 1U;
    } else {
        g_aiwb2_lua_service_cipserver_status = AIWB2_OK;
    }
    /* IP readback is diagnostic only; the server is already listening, so a
     * failed query must not fail the whole setup. */
    g_aiwb2_lua_service_cifsr_status = collect_ip_info(ip_query_cmd);
    return AIWB2_OK;
}

static aiwb2_status_t setup_softap_server(void)
{
    char cmd[WIFI_LUA_CMD_MAX];
    g_aiwb2_lua_service_cwmode_status = send_cmd_wait_ok("AT+WMODE=2,0", 2000U);
    if (g_aiwb2_lua_service_cwmode_status != AIWB2_OK) {
        return g_aiwb2_lua_service_cwmode_status;
    }
    snprintf(cmd, sizeof(cmd), "AT+WAP=%s,%s,%u",
             AIWB2_LUA_SERVICE_AP_SSID,
             AIWB2_LUA_SERVICE_AP_PASSWORD,
             (unsigned int)AIWB2_LUA_SERVICE_AP_CHANNEL);
    if (send_cmd_wait_ok(cmd, 3000U) != AIWB2_OK) {
        return AIWB2_ERROR;
    }
    return setup_socket_server("AT+WAP?");
}

static aiwb2_status_t setup_sta_server(void)
{
    char cmd[WIFI_LUA_CMD_MAX];
    int cmd_len;
    if ((AIWB2_TCP_TEST_STA_SSID[0] == '\0') ||
        (AIWB2_TCP_TEST_STA_PASSWORD[0] == '\0')) {
        g_aiwb2_lua_service_cwjap_status = AIWB2_INVALID_ARG;
        return AIWB2_INVALID_ARG;
    }
    g_aiwb2_lua_service_cwmode_status = send_cmd_wait_ok("AT+WMODE=1,0", 2000U);
    if (g_aiwb2_lua_service_cwmode_status != AIWB2_OK) {
        return g_aiwb2_lua_service_cwmode_status;
    }
    /* WDISCONNECT keeps the radio busy for a while: its OK arrives late and
     * the module answers "[Busy]Cmd running" to anything sent meanwhile.
     * Wait out the disconnect before issuing WJAP. */
    s_wifi_got_ip = 0U;
    (void)send_cmd_wait_ok("AT+WDISCONNECT", 5000U);
    tx_thread_sleep(100U);
    cmd_len = snprintf(cmd, sizeof(cmd), "AT+WJAP=%s,%s",
                       AIWB2_TCP_TEST_STA_SSID,
                       AIWB2_TCP_TEST_STA_PASSWORD);
    if ((cmd_len <= 0) || ((size_t)cmd_len >= sizeof(cmd))) {
        g_aiwb2_lua_service_cwjap_status = AIWB2_ERROR;
        return AIWB2_ERROR;
    }
    /* OK arrives after +EVENT:WIFI_CONNECT; wait for WIFI_GOT_IP separately
     * so the socket server is only created once DHCP has finished.
     * The radio may still be tearing down the old link when WJAP arrives, in
     * which case the module rejects it with "[Busy]Cmd running" - retry. */
    for (uint32_t wjap_try = 0U; wjap_try < 5U; wjap_try++) {
        g_aiwb2_lua_service_cwjap_status = send_cmd_wait_ok(cmd, 20000U);
        if ((g_aiwb2_lua_service_cwjap_status != AIWB2_ERROR) ||
            (strncmp((const char *)g_aiwb2_lua_service_last_at_error, "[Busy]", 6U) != 0)) {
            break;
        }
        tx_thread_sleep(200U);
    }
    if (g_aiwb2_lua_service_cwjap_status != AIWB2_OK) {
        return g_aiwb2_lua_service_cwjap_status;
    }
    g_aiwb2_lua_service_cwjap_status = wait_wifi_got_ip(15000U);
    if (g_aiwb2_lua_service_cwjap_status != AIWB2_OK) {
        return g_aiwb2_lua_service_cwjap_status;
    }
    return setup_socket_server("AT+STAINFO?");
}

void aiwb2_lua_service_run(UART_HandleTypeDef *huart)
{
    aiwb2_at_event_t event;
    uint32_t startup_baudrate;
    uint32_t attempt;

    reset_debug_state();
    startup_baudrate = AIWB2_STARTUP_BAUDRATE;
    g_aiwb2_lua_service_uart_baudrate = startup_baudrate;

    for (attempt = 1U;; attempt++) {
        g_aiwb2_lua_service_init_attempt = attempt;
        g_aiwb2_lua_service_phase = 1U;
        g_aiwb2_lua_service_init_status = aiwb2_init(huart);
        if (g_aiwb2_lua_service_init_status != AIWB2_OK) {
            remember_at_error("AiWB2 init failed");
            g_aiwb2_lua_service_phase = 10U;
            tx_thread_sleep(WIFI_LUA_INIT_RETRY_DELAY_TICKS);
            continue;
        }
        if (reinit_uart_baudrate(huart, startup_baudrate) != AIWB2_OK) {
            g_aiwb2_lua_service_init_status = AIWB2_ERROR;
            remember_at_error("UART init failed");
            g_aiwb2_lua_service_phase = 10U;
            tx_thread_sleep(WIFI_LUA_INIT_RETRY_DELAY_TICKS);
            continue;
        }
        g_aiwb2_lua_service_phase = 2U;
        if (aiwb2_transport_init(huart) != AIWB2_OK) {
            g_aiwb2_lua_service_init_status = AIWB2_ERROR;
            remember_at_error("transport init failed");
            g_aiwb2_lua_service_phase = 10U;
            tx_thread_sleep(WIFI_LUA_INIT_RETRY_DELAY_TICKS);
            continue;
        }
        g_aiwb2_lua_service_phase = 3U;
        if (aiwb2_transport_start_rx() != AIWB2_OK) {
            g_aiwb2_lua_service_init_status = AIWB2_ERROR;
            remember_at_error("transport RX failed");
            g_aiwb2_lua_service_phase = 10U;
            tx_thread_sleep(WIFI_LUA_INIT_RETRY_DELAY_TICKS);
            continue;
        }
        aiwb2_transport_discard_rx();
        tx_thread_sleep(5U);

        g_aiwb2_lua_service_phase = 4U;
        g_aiwb2_lua_service_at_status = send_cmd_wait_ok("AT", 2000U);
        if (g_aiwb2_lua_service_at_status == AIWB2_OK) {
            break;
        }
        g_aiwb2_lua_service_at_status = blocking_at_probe(huart, 1000U);
        if (g_aiwb2_lua_service_at_status == AIWB2_OK) {
            if (set_local_uart_baudrate(huart, startup_baudrate) != AIWB2_OK) {
                g_aiwb2_lua_service_at_status = AIWB2_ERROR;
                remember_at_error("RX restart after AT probe failed");
            } else {
                break;
            }
        }

        g_aiwb2_lua_service_at_retry_count++;
        remember_at_error("AT startup no response");
        (void)HAL_UART_AbortReceive(huart);
        (void)aiwb2_set_boot_mode(AIWB2_BOOT_NORMAL);
        aiwb2_enable();
        aiwb2_release_reset();
        aiwb2_sample_pins();
        g_aiwb2_lua_service_phase = 10U;
        tx_thread_sleep(WIFI_LUA_INIT_RETRY_DELAY_TICKS);
    }
    g_aiwb2_lua_service_phase = 5U;
    if (send_cmd_wait_ok("ATE0", 1000U) != AIWB2_OK) {
        return;
    }
    g_aiwb2_lua_service_phase = 6U;
    if (switch_runtime_baudrate(huart, AIWB2_UART_BAUDRATE) != AIWB2_OK) {
        remember_at_error("UART baud switch failed");
        if (restore_startup_baudrate(huart, startup_baudrate) != AIWB2_OK) {
            return;
        }
        (void)send_cmd_wait_ok("ATE0", 1000U);
    }

    {
        aiwb2_status_t setup_status = AIWB2_ERROR;
        for (uint32_t setup_attempt = 0U; setup_attempt < 3U; setup_attempt++) {
            if (AIWB2_TCP_TEST_MODE == AIWB2_LUA_SERVICE_MODE_STA) {
                g_aiwb2_lua_service_phase = 7U;
                setup_status = setup_sta_server();
            } else if (AIWB2_TCP_TEST_MODE == AIWB2_LUA_SERVICE_MODE_AP) {
                g_aiwb2_lua_service_phase = 8U;
                setup_status = setup_softap_server();
            } else {
                g_aiwb2_lua_service_cwmode_status = AIWB2_INVALID_ARG;
                return;
            }
            if (setup_status == AIWB2_OK) {
                break;
            }
            tx_thread_sleep(WIFI_LUA_INIT_RETRY_DELAY_TICKS);
        }
        if (setup_status != AIWB2_OK) {
            g_aiwb2_lua_service_phase = 11U;
            return;
        }
    }

    g_aiwb2_lua_service_phase = 9U;
    g_aiwb2_lua_service_ready = 1U;
    g_aiwb2_lua_service_loop_running = 1U;
    while (1) {
        while (poll_event(&event, 5U)) {
            dispatch_event(&event);
            drain_tx_queue();
            drain_pending_closes();
            check_upload_timeout();
            g_aiwb2_lua_service_rx_overflow_count = g_aiwb2_transport_rx_overflow_count;
            g_aiwb2_lua_service_uart_error_count = g_aiwb2_transport_uart_error_count;
        }
        drain_tx_queue();
        drain_pending_closes();
        check_upload_timeout();
        g_aiwb2_lua_service_rx_overflow_count = g_aiwb2_transport_rx_overflow_count;
        g_aiwb2_lua_service_uart_error_count = g_aiwb2_transport_uart_error_count;
        tx_thread_sleep(1);
    }
}
