#include "presenters/presenter_awg_toolbar.h"

#include "bridge/ui_backend_cmd.h"
#include "data/awg_data.h"
#include "models/model_awg_config_modal.h"
#include "views/view_awg_bottom_bar.h"
#include "views/view_awg_config_modal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AWG_INPUT_BUFFER_SIZE 24
#define AWG_INPUT_MAX_SIGNIFICANT_DIGITS 6

static awg_numeric_input_target_t s_input_target = AWG_NUMERIC_INPUT_NONE;
static ui_channel_t s_input_channel = UI_CH_1;
static char s_input_buffer[AWG_INPUT_BUFFER_SIZE];
static bool s_replace_on_digit;

typedef enum {
    AWG_INPUT_UNIT_HZ = 0,
    AWG_INPUT_UNIT_KHZ,
    AWG_INPUT_UNIT_MHZ,
    AWG_INPUT_UNIT_S,
    AWG_INPUT_UNIT_MS,
    AWG_INPUT_UNIT_US,
    AWG_INPUT_UNIT_NS,
    AWG_INPUT_UNIT_V,
    AWG_INPUT_UNIT_MV,
    AWG_INPUT_UNIT_DEG
} awg_input_unit_t;

static awg_input_unit_t s_input_unit = AWG_INPUT_UNIT_HZ;

static const char *unit_label(void)
{
    switch (s_input_unit) {
    case AWG_INPUT_UNIT_HZ: return "Hz";
    case AWG_INPUT_UNIT_KHZ: return "kHz";
    case AWG_INPUT_UNIT_MHZ: return "MHz";
    case AWG_INPUT_UNIT_S: return "s";
    case AWG_INPUT_UNIT_MS: return "ms";
    case AWG_INPUT_UNIT_US: return "us";
    case AWG_INPUT_UNIT_NS: return "ns";
    case AWG_INPUT_UNIT_V:
        return s_input_target == AWG_NUMERIC_INPUT_AMPLITUDE ? "Vpp" : "Vdc";
    case AWG_INPUT_UNIT_MV:
        return s_input_target == AWG_NUMERIC_INPUT_AMPLITUDE ? "mVpp" : "mVdc";
    case AWG_INPUT_UNIT_DEG: return "deg";
    default: return "";
    }
}

static float unit_multiplier(void)
{
    switch (s_input_unit) {
    case AWG_INPUT_UNIT_KHZ: return 1000.0f;
    case AWG_INPUT_UNIT_MHZ: return 1000000.0f;
    case AWG_INPUT_UNIT_MS: return 0.001f;
    case AWG_INPUT_UNIT_US: return 0.000001f;
    case AWG_INPUT_UNIT_NS: return 0.000000001f;
    case AWG_INPUT_UNIT_MV: return 0.001f;
    default: return 1.0f;
    }
}

static float abs_float(float value)
{
    return value < 0.0f ? -value : value;
}

static const char *auto_unit_label(awg_numeric_input_target_t target, float base_value)
{
    float magnitude = abs_float(base_value);
    switch (target) {
    case AWG_NUMERIC_INPUT_FREQUENCY:
        if (magnitude >= 1000000.0f) return "MHz";
        if (magnitude >= 1000.0f) return "kHz";
        return "Hz";
    case AWG_NUMERIC_INPUT_PERIOD:
        if (magnitude > 0.0f && magnitude < 0.000001f) return "ns";
        if (magnitude > 0.0f && magnitude < 0.001f) return "us";
        if (magnitude > 0.0f && magnitude < 1.0f) return "ms";
        return "s";
    case AWG_NUMERIC_INPUT_AMPLITUDE:
        return magnitude > 0.0f && magnitude < 1.0f ? "mVpp" : "Vpp";
    case AWG_NUMERIC_INPUT_OFFSET:
    case AWG_NUMERIC_INPUT_HIGH:
    case AWG_NUMERIC_INPUT_LOW:
        return magnitude > 0.0f && magnitude < 1.0f ? "mVdc" : "Vdc";
    case AWG_NUMERIC_INPUT_PHASE:
        return "deg";
    default:
        return "";
    }
}

static float auto_unit_multiplier(awg_numeric_input_target_t target, float base_value)
{
    float magnitude = abs_float(base_value);
    switch (target) {
    case AWG_NUMERIC_INPUT_FREQUENCY:
        if (magnitude >= 1000000.0f) return 1000000.0f;
        if (magnitude >= 1000.0f) return 1000.0f;
        return 1.0f;
    case AWG_NUMERIC_INPUT_PERIOD:
        if (magnitude > 0.0f && magnitude < 0.000001f) return 0.000000001f;
        if (magnitude > 0.0f && magnitude < 0.001f) return 0.000001f;
        if (magnitude > 0.0f && magnitude < 1.0f) return 0.001f;
        return 1.0f;
    case AWG_NUMERIC_INPUT_AMPLITUDE:
    case AWG_NUMERIC_INPUT_OFFSET:
    case AWG_NUMERIC_INPUT_HIGH:
    case AWG_NUMERIC_INPUT_LOW:
        return magnitude > 0.0f && magnitude < 1.0f ? 0.001f : 1.0f;
    default:
        return 1.0f;
    }
}

static int significant_digit_count(const char *text)
{
    int count = 0;
    bool seen_non_zero = false;
    bool any_digit = false;

    for (const char *p = text; *p; p++) {
        if (*p < '0' || *p > '9') continue;
        any_digit = true;
        if (*p != '0') seen_non_zero = true;
        if (seen_non_zero) count++;
    }

    return count > 0 ? count : (any_digit ? 1 : 0);
}

static bool can_append_input_char(char value)
{
    char candidate[AWG_INPUT_BUFFER_SIZE];
    size_t length = strlen(s_input_buffer);
    if (length >= AWG_INPUT_BUFFER_SIZE - 1) return false;
    snprintf(candidate, sizeof(candidate), "%s%c", s_input_buffer, value);
    return significant_digit_count(candidate) <= AWG_INPUT_MAX_SIGNIFICANT_DIGITS;
}

static uint16_t selected_unit_index(void)
{
    switch (s_input_target) {
    case AWG_NUMERIC_INPUT_FREQUENCY:
        if (s_input_unit == AWG_INPUT_UNIT_KHZ) return 1;
        if (s_input_unit == AWG_INPUT_UNIT_MHZ) return 2;
        return 0;
    case AWG_NUMERIC_INPUT_PERIOD:
        if (s_input_unit == AWG_INPUT_UNIT_MS) return 1;
        if (s_input_unit == AWG_INPUT_UNIT_US) return 2;
        if (s_input_unit == AWG_INPUT_UNIT_NS) return 3;
        return 0;
    case AWG_NUMERIC_INPUT_AMPLITUDE:
    case AWG_NUMERIC_INPUT_OFFSET:
    case AWG_NUMERIC_INPUT_HIGH:
    case AWG_NUMERIC_INPUT_LOW:
        return s_input_unit == AWG_INPUT_UNIT_MV ? 1 : 0;
    default:
        return 0;
    }
}

static void update_unit_dropdown(void)
{
    if (!awg_toolbar_unit_btn) return;

    switch (s_input_target) {
    case AWG_NUMERIC_INPUT_FREQUENCY:
        lv_dropdown_set_options(awg_toolbar_unit_btn, "Hz\nkHz\nMHz");
        break;
    case AWG_NUMERIC_INPUT_PERIOD:
        lv_dropdown_set_options(awg_toolbar_unit_btn, "s\nms\nus\nns");
        break;
    case AWG_NUMERIC_INPUT_AMPLITUDE:
        lv_dropdown_set_options(awg_toolbar_unit_btn, "Vpp\nmVpp");
        break;
    case AWG_NUMERIC_INPUT_OFFSET:
    case AWG_NUMERIC_INPUT_HIGH:
    case AWG_NUMERIC_INPUT_LOW:
        lv_dropdown_set_options(awg_toolbar_unit_btn, "Vdc\nmVdc");
        break;
    case AWG_NUMERIC_INPUT_PHASE:
        lv_dropdown_set_options(awg_toolbar_unit_btn, "deg");
        break;
    default:
        lv_dropdown_set_options(awg_toolbar_unit_btn, "Unit");
        break;
    }
    lv_dropdown_set_selected(awg_toolbar_unit_btn, selected_unit_index());
}

static void refresh_numeric_input(void)
{
    update_unit_dropdown();
    view_awg_toolbar_set_numeric_input("", "", true);
    view_awg_config_modal_set_numeric_edit(s_input_channel, s_input_target,
                                           s_input_buffer, unit_label(), true);
}

void presenter_awg_toolbar_cancel_numeric_input(void)
{
    if (s_input_target == AWG_NUMERIC_INPUT_NONE) return;
    s_input_target = AWG_NUMERIC_INPUT_NONE;
    s_input_buffer[0] = '\0';
    update_unit_dropdown();
    view_awg_toolbar_set_numeric_input("", "", false);
    view_awg_config_modal_set_numeric_edit(UI_CH_1, AWG_NUMERIC_INPUT_NONE,
                                           "", "", false);
}

static float clamp_value(float value, float minimum, float maximum)
{
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

static void append_input_char(char value)
{
    if (s_input_target == AWG_NUMERIC_INPUT_NONE) return;
    if (s_replace_on_digit) {
        s_input_buffer[0] = '\0';
        s_replace_on_digit = false;
    }
    if (!can_append_input_char(value)) return;
    size_t length = strlen(s_input_buffer);
    s_input_buffer[length] = value;
    s_input_buffer[length + 1] = '\0';
    refresh_numeric_input();
}

static void digit_button_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    int digit = (int)(uintptr_t)lv_event_get_user_data(event);
    if (digit < 0 || digit > 9) return;
    append_input_char((char)('0' + digit));
}

static void decimal_button_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_input_target == AWG_NUMERIC_INPUT_NONE) return;
    if (s_replace_on_digit) {
        snprintf(s_input_buffer, sizeof(s_input_buffer), "0.");
        s_replace_on_digit = false;
        refresh_numeric_input();
    } else if (!strchr(s_input_buffer, '.')) {
        append_input_char('.');
    }
}

static void sign_button_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_input_target == AWG_NUMERIC_INPUT_NONE) return;
    size_t length = strlen(s_input_buffer);
    if (s_input_buffer[0] == '-') {
        memmove(s_input_buffer, s_input_buffer + 1, length);
    } else if (length < AWG_INPUT_BUFFER_SIZE - 1) {
        memmove(s_input_buffer + 1, s_input_buffer, length + 1);
        s_input_buffer[0] = '-';
    }
    s_replace_on_digit = false;
    refresh_numeric_input();
}

static void delete_button_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_input_target == AWG_NUMERIC_INPUT_NONE) return;
    if (s_replace_on_digit) {
        s_input_buffer[0] = '\0';
        s_replace_on_digit = false;
    } else {
        size_t length = strlen(s_input_buffer);
        if (length > 0) s_input_buffer[length - 1] = '\0';
    }
    refresh_numeric_input();
}

static void enter_button_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_input_target == AWG_NUMERIC_INPUT_NONE || !s_input_buffer[0]) return;

    char *end = NULL;
    float value = strtof(s_input_buffer, &end);
    if (end == s_input_buffer || *end != '\0') return;
    value *= unit_multiplier();

    switch (s_input_target) {
    case AWG_NUMERIC_INPUT_FREQUENCY:
        value = clamp_value(value, 0.0f, 100000000.0f);
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_AWG, UI_BACKEND_CMD_AWG_SET_PARAM,
                                    s_input_channel, AWG_PARAM_FREQ, value, 0, 0);
        awg_data_set_data(s_input_channel, AWG_PARAM_FREQ, value);
        break;
    case AWG_NUMERIC_INPUT_PERIOD:
        value = clamp_value(value, 0.00000001f, 1000000.0f);
        value = clamp_value(1.0f / value, 0.0f, 100000000.0f);
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_AWG, UI_BACKEND_CMD_AWG_SET_PARAM,
                                    s_input_channel, AWG_PARAM_FREQ, value, 0, 0);
        awg_data_set_data(s_input_channel, AWG_PARAM_FREQ, value);
        break;
    case AWG_NUMERIC_INPUT_AMPLITUDE:
        value = clamp_value(value, 0.0f, 20.0f);
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_AWG, UI_BACKEND_CMD_AWG_SET_PARAM,
                                    s_input_channel, AWG_PARAM_VPP, value, 0, 0);
        awg_data_set_data(s_input_channel, AWG_PARAM_VPP, value);
        break;
    case AWG_NUMERIC_INPUT_OFFSET:
        value = clamp_value(value, -10.0f, 10.0f);
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_AWG, UI_BACKEND_CMD_AWG_SET_PARAM,
                                    s_input_channel, AWG_PARAM_OFFSET, value, 0, 0);
        awg_data_set_data(s_input_channel, AWG_PARAM_OFFSET, value);
        break;
    case AWG_NUMERIC_INPUT_HIGH: {
        float low = awg_data_get_data(s_input_channel, AWG_PARAM_OFFSET) -
                    awg_data_get_data(s_input_channel, AWG_PARAM_VPP) / 2.0f;
        float high = clamp_value(value, -10.0f, 10.0f);
        float vpp = clamp_value(high - low, 0.0f, 20.0f);
        float offset = clamp_value((high + low) / 2.0f, -10.0f, 10.0f);
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_AWG, UI_BACKEND_CMD_AWG_SET_PARAM,
                                    s_input_channel, AWG_PARAM_VPP, vpp, 0, 0);
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_AWG, UI_BACKEND_CMD_AWG_SET_PARAM,
                                    s_input_channel, AWG_PARAM_OFFSET, offset, 0, 0);
        awg_data_set_data(s_input_channel, AWG_PARAM_VPP, vpp);
        awg_data_set_data(s_input_channel, AWG_PARAM_OFFSET, offset);
        value = high;
        break;
    }
    case AWG_NUMERIC_INPUT_LOW: {
        float high = awg_data_get_data(s_input_channel, AWG_PARAM_OFFSET) +
                     awg_data_get_data(s_input_channel, AWG_PARAM_VPP) / 2.0f;
        float low = clamp_value(value, -10.0f, 10.0f);
        float vpp = clamp_value(high - low, 0.0f, 20.0f);
        float offset = clamp_value((high + low) / 2.0f, -10.0f, 10.0f);
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_AWG, UI_BACKEND_CMD_AWG_SET_PARAM,
                                    s_input_channel, AWG_PARAM_VPP, vpp, 0, 0);
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_AWG, UI_BACKEND_CMD_AWG_SET_PARAM,
                                    s_input_channel, AWG_PARAM_OFFSET, offset, 0, 0);
        awg_data_set_data(s_input_channel, AWG_PARAM_VPP, vpp);
        awg_data_set_data(s_input_channel, AWG_PARAM_OFFSET, offset);
        value = low;
        break;
    }
    case AWG_NUMERIC_INPUT_PHASE:
        value = clamp_value(value, -360.0f, 360.0f);
        model_awg_config_modal_set_phase(s_input_channel, value);
        break;
    default:
        return;
    }

    view_awg_config_modal_set_numeric_unit(s_input_channel, s_input_target,
                                           auto_unit_label(s_input_target, value),
                                           auto_unit_multiplier(s_input_target, value));

    s_input_target = AWG_NUMERIC_INPUT_NONE;
    s_input_buffer[0] = '\0';
    view_awg_toolbar_set_numeric_input("", "", false);
    view_awg_config_modal_set_numeric_edit(UI_CH_1, AWG_NUMERIC_INPUT_NONE,
                                           "", "", false);
    view_awg_config_modal_update();
    view_awg_bottom_bar_update();
}

static void unit_dropdown_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_VALUE_CHANGED ||
        s_input_target == AWG_NUMERIC_INPUT_NONE) return;

    uint16_t selected = lv_dropdown_get_selected(awg_toolbar_unit_btn);
    switch (s_input_target) {
    case AWG_NUMERIC_INPUT_FREQUENCY:
        if (selected == 1) s_input_unit = AWG_INPUT_UNIT_KHZ;
        else if (selected == 2) s_input_unit = AWG_INPUT_UNIT_MHZ;
        else s_input_unit = AWG_INPUT_UNIT_HZ;
        break;
    case AWG_NUMERIC_INPUT_PERIOD:
        if (selected == 1) s_input_unit = AWG_INPUT_UNIT_MS;
        else if (selected == 2) s_input_unit = AWG_INPUT_UNIT_US;
        else if (selected == 3) s_input_unit = AWG_INPUT_UNIT_NS;
        else s_input_unit = AWG_INPUT_UNIT_S;
        break;
    case AWG_NUMERIC_INPUT_AMPLITUDE:
    case AWG_NUMERIC_INPUT_OFFSET:
    case AWG_NUMERIC_INPUT_HIGH:
    case AWG_NUMERIC_INPUT_LOW:
        s_input_unit = selected == 1 ? AWG_INPUT_UNIT_MV : AWG_INPUT_UNIT_V;
        break;
    case AWG_NUMERIC_INPUT_PHASE:
        s_input_unit = AWG_INPUT_UNIT_DEG;
        break;
    default:
        return;
    }
    refresh_numeric_input();
}

static void cancel_button_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED) {
        presenter_awg_toolbar_cancel_numeric_input();
    }
}

static void prepare_input_unit(float base_value, awg_numeric_input_target_t target)
{
    switch (target) {
    case AWG_NUMERIC_INPUT_FREQUENCY:
        if (abs_float(base_value) >= 1000000.0f) {
            s_input_unit = AWG_INPUT_UNIT_MHZ;
        } else if (abs_float(base_value) >= 1000.0f) {
            s_input_unit = AWG_INPUT_UNIT_KHZ;
        } else {
            s_input_unit = AWG_INPUT_UNIT_HZ;
        }
        break;
    case AWG_NUMERIC_INPUT_PERIOD:
        if (abs_float(base_value) > 0.0f && abs_float(base_value) < 0.000001f) {
            s_input_unit = AWG_INPUT_UNIT_NS;
        } else if (abs_float(base_value) > 0.0f && abs_float(base_value) < 0.001f) {
            s_input_unit = AWG_INPUT_UNIT_US;
        } else if (abs_float(base_value) > 0.0f && abs_float(base_value) < 1.0f) {
            s_input_unit = AWG_INPUT_UNIT_MS;
        } else {
            s_input_unit = AWG_INPUT_UNIT_S;
        }
        break;
    case AWG_NUMERIC_INPUT_AMPLITUDE:
    case AWG_NUMERIC_INPUT_OFFSET:
    case AWG_NUMERIC_INPUT_HIGH:
    case AWG_NUMERIC_INPUT_LOW:
        s_input_unit = abs_float(base_value) > 0.0f && abs_float(base_value) < 1.0f
                           ? AWG_INPUT_UNIT_MV
                           : AWG_INPUT_UNIT_V;
        break;
    case AWG_NUMERIC_INPUT_PHASE:
        s_input_unit = AWG_INPUT_UNIT_DEG;
        break;
    default:
        break;
    }
    s_input_buffer[0] = '\0';
}

static bool target_current_value(ui_channel_t channel,
                                 awg_numeric_input_target_t target,
                                 float *value)
{
    if (channel >= UI_CH_COUNT || !value) return false;

    switch (target) {
    case AWG_NUMERIC_INPUT_FREQUENCY:
        *value = awg_data_get_data(channel, AWG_PARAM_FREQ);
        return true;
    case AWG_NUMERIC_INPUT_PERIOD: {
        float freq = awg_data_get_data(channel, AWG_PARAM_FREQ);
        *value = freq > 0.0f ? 1.0f / freq : 0.0f;
        return true;
    }
    case AWG_NUMERIC_INPUT_AMPLITUDE:
        *value = awg_data_get_data(channel, AWG_PARAM_VPP);
        return true;
    case AWG_NUMERIC_INPUT_OFFSET:
        *value = awg_data_get_data(channel, AWG_PARAM_OFFSET);
        return true;
    case AWG_NUMERIC_INPUT_HIGH:
        *value = awg_data_get_data(channel, AWG_PARAM_OFFSET) +
                 awg_data_get_data(channel, AWG_PARAM_VPP) / 2.0f;
        return true;
    case AWG_NUMERIC_INPUT_LOW:
        *value = awg_data_get_data(channel, AWG_PARAM_OFFSET) -
                 awg_data_get_data(channel, AWG_PARAM_VPP) / 2.0f;
        return true;
    case AWG_NUMERIC_INPUT_PHASE:
        *value = model_awg_config_modal_get_phase(channel);
        return true;
    default:
        return false;
    }
}

void presenter_awg_toolbar_set_numeric_context(ui_channel_t channel,
                                               awg_numeric_input_target_t target)
{
    if (channel >= UI_CH_COUNT || target <= AWG_NUMERIC_INPUT_NONE ||
        target > AWG_NUMERIC_INPUT_PHASE) return;

    float value = 0.0f;
    if (!target_current_value(channel, target, &value)) return;

    s_input_channel = channel;
    s_input_target = target;
    s_replace_on_digit = false;
    prepare_input_unit(value, target);
    update_unit_dropdown();
    view_awg_toolbar_update();
}

void presenter_awg_toolbar_begin_numeric_input(ui_channel_t channel,
                                               awg_numeric_input_target_t target)
{
    if (channel >= UI_CH_COUNT || target <= AWG_NUMERIC_INPUT_NONE ||
        target > AWG_NUMERIC_INPUT_PHASE) return;

    presenter_awg_toolbar_cancel_numeric_input();
    s_input_channel = channel;
    s_input_target = target;
    s_replace_on_digit = false;
    awg_data_set_selected_channel(channel);

    float value = 0.0f;
    if (!target_current_value(channel, target, &value)) return;

    prepare_input_unit(value, target);
    view_awg_toolbar_update();
    refresh_numeric_input();
}

static void wave_button_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    awg_wave_type_t wave = (awg_wave_type_t)(uintptr_t)lv_event_get_user_data(e);
    ui_channel_t ch = awg_data_get_selected_channel();
    if (ch >= UI_CH_COUNT || wave >= AWG_WAVE_COUNT) return;

    presenter_awg_toolbar_cancel_numeric_input();
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_AWG, UI_BACKEND_CMD_AWG_SET_WAVE_TYPE,
                                ch, 0, 0.0f, (int32_t)wave, (uint32_t)wave);
    awg_data_set_wave_type(ch, wave);
    view_awg_toolbar_update();
    view_awg_bottom_bar_update();
}

static void channel_button_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    ui_channel_t ch = (ui_channel_t)(uintptr_t)lv_event_get_user_data(e);
    if (ch >= UI_CH_COUNT) return;

    presenter_awg_toolbar_cancel_numeric_input();
    awg_data_set_selected_channel(ch);
    view_awg_toolbar_update();
    view_awg_bottom_bar_update();
}

void event_init_awg_toolbar(void)
{
    for (int i = 0; i < AWG_WAVE_COUNT; i++) {
        lv_obj_add_event_cb(awg_toolbar_wave_btns[i],
                            wave_button_event_cb,
                            LV_EVENT_CLICKED,
                            (void *)(uintptr_t)AWG_WAVE_META[i].wave_type);
    }

    for (int ch = 0; ch < UI_CH_COUNT; ch++) {
        lv_obj_add_event_cb(awg_toolbar_channel_btns[ch],
                            channel_button_event_cb,
                            LV_EVENT_CLICKED,
                            (void *)(uintptr_t)ch);
    }

    for (int digit = 0; digit <= 9; digit++) {
        lv_obj_add_event_cb(awg_toolbar_digit_btns[digit],
                            digit_button_event_cb,
                            LV_EVENT_CLICKED,
                            (void *)(uintptr_t)digit);
    }
    lv_obj_add_event_cb(awg_toolbar_sign_btn, sign_button_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(awg_toolbar_decimal_btn, decimal_button_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(awg_toolbar_unit_btn, unit_dropdown_event_cb,
                        LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(awg_toolbar_delete_btn, delete_button_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(awg_toolbar_cancel_btn, cancel_button_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(awg_toolbar_enter_btn, enter_button_event_cb, LV_EVENT_CLICKED, NULL);
}
