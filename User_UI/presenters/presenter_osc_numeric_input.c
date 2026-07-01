#include "presenters/presenter_osc_numeric_input.h"

#include "bridge/ui_backend_cmd.h"
#include "bridge/ui_backend_data.h"
#include "data/osc_data.h"
#include "views/view_osc_channel_dialog.h"
#include "views/view_osc_toolbar.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INPUT_BUFFER_SIZE 24
#define INPUT_MAX_SIGNIFICANT_DIGITS 6
#define INPUT_TIMEOUT_MS 1500U

typedef enum { INPUT_UNIT_V, INPUT_UNIT_MV, INPUT_UNIT_S, INPUT_UNIT_MS,
               INPUT_UNIT_US, INPUT_UNIT_NS } input_unit_t;

static osc_numeric_input_target_t s_target;
static ui_channel_t s_channel = UI_CH_1;
static input_unit_t s_unit;
static char s_buffer[INPUT_BUFFER_SIZE];
static bool s_replace_on_digit;
static bool s_pending;
static uint32_t s_pending_seq;
static float s_previous_value;

static float abs_value(float value) { return value < 0.0f ? -value : value; }

static bool is_time_target(void)
{
    return s_target == OSC_NUMERIC_INPUT_TIME_OFFSET ||
           s_target == OSC_NUMERIC_INPUT_TIME_SCALE;
}

static bool allows_negative(void)
{
    return s_target == OSC_NUMERIC_INPUT_VOLTAGE_OFFSET ||
           s_target == OSC_NUMERIC_INPUT_TIME_OFFSET ||
           s_target == OSC_NUMERIC_INPUT_TRIGGER_LEVEL;
}

static const char *unit_label(void)
{
    switch (s_unit) {
    case INPUT_UNIT_MV: return "mV";
    case INPUT_UNIT_S: return "s";
    case INPUT_UNIT_MS: return "ms";
    case INPUT_UNIT_US: return "us";
    case INPUT_UNIT_NS: return "ns";
    default: return "V";
    }
}

static float unit_multiplier(void)
{
    switch (s_unit) {
    case INPUT_UNIT_MV: return 0.001f;
    case INPUT_UNIT_MS: return 0.001f;
    case INPUT_UNIT_US: return 0.000001f;
    case INPUT_UNIT_NS: return 0.000000001f;
    default: return 1.0f;
    }
}

static float current_value(void)
{
    switch (s_target) {
    case OSC_NUMERIC_INPUT_VOLTAGE_OFFSET: return osc_data_get_voltage_offset(s_channel);
    case OSC_NUMERIC_INPUT_TIME_OFFSET: return osc_data_get_time_offset();
    case OSC_NUMERIC_INPUT_TRIGGER_LEVEL: return osc_data_get_trigger_level(s_channel);
    case OSC_NUMERIC_INPUT_VOLTAGE_SCALE: return osc_data_get_voltage_scale(s_channel);
    case OSC_NUMERIC_INPUT_TIME_SCALE: return osc_data_get_time_scale();
    default: return 0.0f;
    }
}

static ui_backend_numeric_range_t current_range(void)
{
    ui_backend_osc_numeric_capabilities_t caps;
    ui_backend_data_get_osc_numeric_capabilities(&caps);
    switch (s_target) {
    case OSC_NUMERIC_INPUT_VOLTAGE_OFFSET: return caps.voltage_offset[s_channel];
    case OSC_NUMERIC_INPUT_TIME_OFFSET: return caps.time_offset;
    case OSC_NUMERIC_INPUT_TRIGGER_LEVEL: return caps.trigger_level[s_channel];
    case OSC_NUMERIC_INPUT_VOLTAGE_SCALE: return caps.voltage_scale[s_channel];
    default: return caps.time_scale;
    }
}

static void set_local_value(float value)
{
    switch (s_target) {
    case OSC_NUMERIC_INPUT_VOLTAGE_OFFSET: osc_data_set_voltage_offset(s_channel, value); break;
    case OSC_NUMERIC_INPUT_TIME_OFFSET: osc_data_set_time_offset(value); break;
    case OSC_NUMERIC_INPUT_TRIGGER_LEVEL: osc_data_set_trigger_level(s_channel, value); break;
    case OSC_NUMERIC_INPUT_VOLTAGE_SCALE: osc_data_set_voltage_scale(s_channel, value); break;
    case OSC_NUMERIC_INPUT_TIME_SCALE: osc_data_set_time_scale(value); break;
    default: break;
    }
    view_osc_channel_dialog_update();
}

static ui_backend_cmd_type_t command_type(void)
{
    switch (s_target) {
    case OSC_NUMERIC_INPUT_VOLTAGE_OFFSET: return UI_BACKEND_CMD_OSC_SET_VOLTAGE_OFFSET;
    case OSC_NUMERIC_INPUT_TIME_OFFSET: return UI_BACKEND_CMD_OSC_SET_TIME_OFFSET;
    case OSC_NUMERIC_INPUT_TRIGGER_LEVEL: return UI_BACKEND_CMD_OSC_SET_TRIGGER_LEVEL;
    case OSC_NUMERIC_INPUT_VOLTAGE_SCALE: return UI_BACKEND_CMD_OSC_SET_VOLTAGE_SCALE;
    default: return UI_BACKEND_CMD_OSC_SET_TIME_SCALE;
    }
}

static void refresh(const char *status)
{
    view_osc_toolbar_numeric_set_value(s_buffer, unit_label(), status);
}

static void refresh_range_hint(void)
{
    ui_backend_numeric_range_t range = current_range();
    float multiplier = unit_multiplier();
    char status[64];
    snprintf(status, sizeof(status), "Range %.4g .. %.4g %s",
             range.minimum / multiplier, range.maximum / multiplier, unit_label());
    refresh(status);
}

static int significant_digits(const char *text)
{
    int count = 0;
    bool nonzero = false;
    bool any = false;
    for (const char *p = text; *p; p++) {
        if (*p < '0' || *p > '9') continue;
        any = true;
        if (*p != '0') nonzero = true;
        if (nonzero) count++;
    }
    return count ? count : (any ? 1 : 0);
}

static void append_char(char c)
{
    if (!s_target || s_pending) return;
    if (s_replace_on_digit) { s_buffer[0] = '\0'; s_replace_on_digit = false; }
    size_t len = strlen(s_buffer);
    if (len >= sizeof(s_buffer) - 1) return;
    char candidate[INPUT_BUFFER_SIZE];
    memcpy(candidate, s_buffer, len);
    candidate[len] = c;
    candidate[len + 1] = '\0';
    if (significant_digits(candidate) > INPUT_MAX_SIGNIFICANT_DIGITS) return;
    s_buffer[len] = c;
    s_buffer[len + 1] = '\0';
    refresh_range_hint();
}

static void digit_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_CLICKED)
        append_char((char)('0' + (int)(uintptr_t)lv_event_get_user_data(e)));
}

static void decimal_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED || s_pending) return;
    if (s_replace_on_digit) {
        snprintf(s_buffer, sizeof(s_buffer), "0.");
        s_replace_on_digit = false;
        refresh_range_hint();
    } else if (!strchr(s_buffer, '.')) append_char('.');
}

static void sign_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED || !allows_negative() || s_pending) return;
    size_t len = strlen(s_buffer);
    if (s_buffer[0] == '-') memmove(s_buffer, s_buffer + 1, len);
    else if (len < sizeof(s_buffer) - 1) {
        memmove(s_buffer + 1, s_buffer, len + 1); s_buffer[0] = '-';
    }
    s_replace_on_digit = false;
    refresh_range_hint();
}

static void delete_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED || s_pending) return;
    if (s_replace_on_digit) { s_buffer[0] = '\0'; s_replace_on_digit = false; }
    else { size_t len = strlen(s_buffer); if (len) s_buffer[len - 1] = '\0'; }
    refresh_range_hint();
}

static void unit_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED || s_pending) return;
    uint16_t selected = lv_dropdown_get_selected(osc_numeric_unit_dropdown);
    if (is_time_target()) s_unit = (input_unit_t)(INPUT_UNIT_S + selected);
    else s_unit = selected ? INPUT_UNIT_MV : INPUT_UNIT_V;
    refresh_range_hint();
}

static void enter_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED || s_pending || !s_buffer[0] ||
        strcmp(s_buffer, "-") == 0) return;
    char *end = NULL;
    float value = strtof(s_buffer, &end) * unit_multiplier();
    if (end == s_buffer || *end || !isfinite(value) ||
        (!allows_negative() && value <= 0.0f)) {
        refresh("Invalid value");
        return;
    }
    ui_backend_numeric_range_t range = current_range();
    if (value < range.minimum || value > range.maximum) {
        char status[64];
        snprintf(status, sizeof(status), "Range %.4g .. %.4g base units",
                 range.minimum, range.maximum);
        refresh(status);
        return;
    }
    s_previous_value = current_value();
    ui_backend_result_t result = ui_backend_cmd_submit_value_tracked(
        UI_BACKEND_DOMAIN_OSC, command_type(),
        is_time_target() ? UI_CH_NONE : s_channel, 0, value, 0, 0, &s_pending_seq);
    if (result != UI_BACKEND_OK) { refresh("Command queue full"); return; }
    set_local_value(value);
    s_pending = true;
    refresh("Applying...");
}

static void cancel_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && !s_pending)
        presenter_osc_numeric_input_cancel();
}

void presenter_osc_numeric_input_begin(osc_numeric_input_target_t target, ui_channel_t channel)
{
    if (target <= OSC_NUMERIC_INPUT_NONE || target > OSC_NUMERIC_INPUT_TIME_SCALE) return;
    if (s_target != OSC_NUMERIC_INPUT_NONE) presenter_osc_numeric_input_force_cancel();
    if (channel >= UI_CH_COUNT) channel = UI_CH_1;
    s_target = target; s_channel = channel; s_pending = false; s_pending_seq = 0;
    float value = current_value();
    float magnitude = abs_value(value);
    if (is_time_target()) {
        if (magnitude > 0.0f && magnitude < 0.000001f) s_unit = INPUT_UNIT_NS;
        else if (magnitude > 0.0f && magnitude < 0.001f) s_unit = INPUT_UNIT_US;
        else if (magnitude > 0.0f && magnitude < 1.0f) s_unit = INPUT_UNIT_MS;
        else s_unit = INPUT_UNIT_S;
    } else s_unit = magnitude > 0.0f && magnitude < 1.0f ? INPUT_UNIT_MV : INPUT_UNIT_V;
    snprintf(s_buffer, sizeof(s_buffer), "%.6g", value / unit_multiplier());
    s_replace_on_digit = true;
    view_osc_toolbar_numeric_open(target, channel, is_time_target(),
                                  s_buffer, unit_label());
    refresh_range_hint();
}

void presenter_osc_numeric_input_cancel(void)
{
    if (s_pending) return;
    s_target = OSC_NUMERIC_INPUT_NONE;
    view_osc_toolbar_numeric_close();
}

void presenter_osc_numeric_input_force_cancel(void)
{
    if (s_target == OSC_NUMERIC_INPUT_NONE) return;
    if (s_pending) {
        set_local_value(s_previous_value);
        s_pending = false;
        s_pending_seq = 0;
    }
    s_target = OSC_NUMERIC_INPUT_NONE;
    view_osc_toolbar_numeric_close();
}

bool presenter_osc_numeric_input_is_active(void) { return s_target != OSC_NUMERIC_INPUT_NONE; }

void presenter_osc_numeric_input_update(void)
{
    if (!s_pending) return;
    ui_backend_cmd_mark_timeouts(lv_tick_get(), INPUT_TIMEOUT_MS);
    ui_backend_cmd_status_t status;
    if (!ui_backend_cmd_status(s_pending_seq, &status) ||
        status.state == UI_BACKEND_CMD_PENDING) return;
    s_pending = false;
    if (status.state == UI_BACKEND_CMD_ACKED) {
        set_local_value(status.actual_value);
        s_target = OSC_NUMERIC_INPUT_NONE;
        view_osc_toolbar_numeric_close();
    } else if (status.state == UI_BACKEND_CMD_TIMED_OUT &&
               ui_backend_cmd_discard_queued(s_pending_seq)) {
        s_target = OSC_NUMERIC_INPUT_NONE;
        view_osc_toolbar_numeric_close();
    } else {
        set_local_value(s_previous_value);
        refresh(status.state == UI_BACKEND_CMD_TIMED_OUT ? "Backend timeout" : "Backend rejected");
    }
}

void event_init_osc_numeric_input(void)
{
    for (int i = 0; i < 10; i++)
        lv_obj_add_event_cb(osc_numeric_digit_btns[i], digit_cb, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)i);
    lv_obj_add_event_cb(osc_numeric_sign_btn, sign_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(osc_numeric_decimal_btn, decimal_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(osc_numeric_delete_btn, delete_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(osc_numeric_cancel_btn, cancel_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(osc_numeric_enter_btn, enter_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(osc_numeric_unit_dropdown, unit_cb, LV_EVENT_VALUE_CHANGED, NULL);
}
