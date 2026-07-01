#include "bridge/ui_backend_cmd.h"
#include "data/ui_sync.h"
#include "lvgl/lvgl.h"
#include <string.h>

#define UI_BACKEND_CMD_QUEUE_CAPACITY 64
#define UI_BACKEND_CMD_STATUS_CAPACITY 64

typedef struct {
    ui_backend_cmd_t cmd;
    ui_backend_cmd_status_t status;
    bool in_use;
} ui_backend_cmd_record_t;

static ui_backend_cmd_t s_queue[UI_BACKEND_CMD_QUEUE_CAPACITY];
static uint32_t s_head;
static uint32_t s_tail;
static uint32_t s_count;
static uint32_t s_next_seq = 1;
static uint32_t s_dropped_count;

static ui_backend_cmd_record_t s_records[UI_BACKEND_CMD_STATUS_CAPACITY];
static uint32_t s_record_cursor;

static uint32_t now_ms(void)
{
    return lv_tick_get();
}

static ui_backend_cmd_record_t *find_record(uint32_t seq)
{
    for (uint32_t i = 0; i < UI_BACKEND_CMD_STATUS_CAPACITY; i++) {
        if (s_records[i].in_use && s_records[i].cmd.seq == seq) return &s_records[i];
    }
    return NULL;
}

static ui_backend_cmd_record_t *alloc_record(void)
{
    ui_backend_cmd_record_t *record = &s_records[s_record_cursor];
    s_record_cursor = (s_record_cursor + 1) % UI_BACKEND_CMD_STATUS_CAPACITY;
    memset(record, 0, sizeof(*record));
    record->in_use = true;
    return record;
}

void ui_backend_cmd_init(void)
{
    UI_LOCK();
    memset(s_queue, 0, sizeof(s_queue));
    memset(s_records, 0, sizeof(s_records));
    s_head = 0;
    s_tail = 0;
    s_count = 0;
    s_next_seq = 1;
    s_dropped_count = 0;
    s_record_cursor = 0;
    UI_UNLOCK();
}

ui_backend_result_t ui_backend_cmd_submit(ui_backend_cmd_t *cmd)
{
    if (!cmd || cmd->domain == UI_BACKEND_DOMAIN_NONE || cmd->type == UI_BACKEND_CMD_NONE) {
        return UI_BACKEND_ERR_INVALID_ARG;
    }

    UI_LOCK();
    if (s_count >= UI_BACKEND_CMD_QUEUE_CAPACITY) {
        s_dropped_count++;
        UI_UNLOCK();
        return UI_BACKEND_ERR_QUEUE_FULL;
    }

    cmd->seq = s_next_seq++;
    if (s_next_seq == 0) s_next_seq = 1;
    cmd->timestamp_ms = now_ms();

    s_queue[s_tail] = *cmd;
    s_tail = (s_tail + 1) % UI_BACKEND_CMD_QUEUE_CAPACITY;
    s_count++;

    ui_backend_cmd_record_t *record = alloc_record();
    record->cmd = *cmd;
    record->status.seq = cmd->seq;
    record->status.state = UI_BACKEND_CMD_PENDING;
    record->status.result = UI_BACKEND_OK;
    record->status.backend_code = 0;
    record->status.actual_value = cmd->value_f32;
    record->status.updated_ms = cmd->timestamp_ms;

    UI_UNLOCK();
    return UI_BACKEND_OK;
}

bool ui_backend_cmd_pop(ui_backend_cmd_t *out)
{
    if (!out) return false;

    UI_LOCK();
    if (s_count == 0) {
        UI_UNLOCK();
        return false;
    }

    *out = s_queue[s_head];
    s_head = (s_head + 1) % UI_BACKEND_CMD_QUEUE_CAPACITY;
    s_count--;
    UI_UNLOCK();
    return true;
}

uint32_t ui_backend_cmd_pending_count(void)
{
    uint32_t count;
    UI_LOCK();
    count = s_count;
    UI_UNLOCK();
    return count;
}

uint32_t ui_backend_cmd_dropped_count(void)
{
    return UI_ATOMIC_LOAD(&s_dropped_count);
}

ui_backend_result_t ui_backend_cmd_ack(uint32_t seq, float actual_value, int32_t backend_code)
{
    UI_LOCK();
    ui_backend_cmd_record_t *record = find_record(seq);
    if (!record) {
        UI_UNLOCK();
        return UI_BACKEND_ERR_NOT_FOUND;
    }
    record->status.state = UI_BACKEND_CMD_ACKED;
    record->status.result = UI_BACKEND_OK;
    record->status.backend_code = backend_code;
    record->status.actual_value = actual_value;
    record->status.updated_ms = now_ms();
    UI_UNLOCK();
    return UI_BACKEND_OK;
}

ui_backend_result_t ui_backend_cmd_reject(uint32_t seq, ui_backend_result_t reason, int32_t backend_code)
{
    UI_LOCK();
    ui_backend_cmd_record_t *record = find_record(seq);
    if (!record) {
        UI_UNLOCK();
        return UI_BACKEND_ERR_NOT_FOUND;
    }
    record->status.state = reason == UI_BACKEND_ERR_TIMEOUT ? UI_BACKEND_CMD_TIMED_OUT
                                                            : UI_BACKEND_CMD_REJECTED;
    record->status.result = reason;
    record->status.backend_code = backend_code;
    record->status.updated_ms = now_ms();
    UI_UNLOCK();
    return UI_BACKEND_OK;
}

uint32_t ui_backend_cmd_mark_timeouts(uint32_t now, uint32_t timeout_ms)
{
    uint32_t changed = 0;
    UI_LOCK();
    for (uint32_t i = 0; i < UI_BACKEND_CMD_STATUS_CAPACITY; i++) {
        ui_backend_cmd_record_t *record = &s_records[i];
        if (!record->in_use || record->status.state != UI_BACKEND_CMD_PENDING) continue;
        if ((now - record->cmd.timestamp_ms) < timeout_ms) continue;

        record->status.state = UI_BACKEND_CMD_TIMED_OUT;
        record->status.result = UI_BACKEND_ERR_TIMEOUT;
        record->status.updated_ms = now;
        changed++;
    }
    UI_UNLOCK();
    return changed;
}

bool ui_backend_cmd_discard_queued(uint32_t seq)
{
    bool found = false;
    UI_LOCK();
    uint32_t old_count = s_count;
    uint32_t old_head = s_head;
    s_head = 0;
    s_tail = 0;
    s_count = 0;
    for (uint32_t i = 0; i < old_count; i++) {
        ui_backend_cmd_t cmd = s_queue[(old_head + i) % UI_BACKEND_CMD_QUEUE_CAPACITY];
        if (cmd.seq == seq) {
            found = true;
            continue;
        }
        s_queue[s_tail] = cmd;
        s_tail = (s_tail + 1) % UI_BACKEND_CMD_QUEUE_CAPACITY;
        s_count++;
    }
    UI_UNLOCK();
    return found;
}

bool ui_backend_cmd_status(uint32_t seq, ui_backend_cmd_status_t *out)
{
    if (!out) return false;

    UI_LOCK();
    ui_backend_cmd_record_t *record = find_record(seq);
    if (!record) {
        UI_UNLOCK();
        return false;
    }
    *out = record->status;
    UI_UNLOCK();
    return true;
}

bool ui_backend_cmd_latest_status(ui_backend_domain_t domain,
                                  ui_backend_cmd_type_t type,
                                  ui_channel_t channel,
                                  uint16_t param_id,
                                  ui_backend_cmd_status_t *out)
{
    if (!out) return false;

    bool found = false;
    ui_backend_cmd_record_t best;
    memset(&best, 0, sizeof(best));

    UI_LOCK();
    for (uint32_t i = 0; i < UI_BACKEND_CMD_STATUS_CAPACITY; i++) {
        ui_backend_cmd_record_t *record = &s_records[i];
        if (!record->in_use) continue;
        if (record->cmd.domain != domain || record->cmd.type != type ||
            record->cmd.channel != channel || record->cmd.param_id != param_id) {
            continue;
        }
        if (!found || record->cmd.seq > best.cmd.seq) {
            best = *record;
            found = true;
        }
    }
    if (found) *out = best.status;
    UI_UNLOCK();
    return found;
}

ui_backend_result_t ui_backend_cmd_submit_value(ui_backend_domain_t domain,
                                                ui_backend_cmd_type_t type,
                                                ui_channel_t channel,
                                                uint16_t param_id,
                                                float value_f32,
                                                int32_t value_i32,
                                                uint32_t value_u32)
{
    return ui_backend_cmd_submit_value_tracked(domain, type, channel, param_id,
                                               value_f32, value_i32, value_u32, NULL);
}

ui_backend_result_t ui_backend_cmd_submit_value_tracked(ui_backend_domain_t domain,
                                                        ui_backend_cmd_type_t type,
                                                        ui_channel_t channel,
                                                        uint16_t param_id,
                                                        float value_f32,
                                                        int32_t value_i32,
                                                        uint32_t value_u32,
                                                        uint32_t *seq_out)
{
    ui_backend_cmd_t cmd;
    memset(&cmd, 0, sizeof(cmd));
    cmd.domain = domain;
    cmd.type = type;
    cmd.channel = channel;
    cmd.param_id = param_id;
    cmd.value_f32 = value_f32;
    cmd.value_i32 = value_i32;
    cmd.value_u32 = value_u32;
    ui_backend_result_t result = ui_backend_cmd_submit(&cmd);
    if (seq_out) *seq_out = result == UI_BACKEND_OK ? cmd.seq : 0;
    return result;
}
