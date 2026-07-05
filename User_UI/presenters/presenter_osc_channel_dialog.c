#include "presenter_osc_channel_dialog.h"

#include "bridge/ui_backend_cmd.h"
#include "data/osc_data.h"
#include "models/model_osc_channel_dialog.h"
#include "models/model_osc_toolbar.h"
#include "presenters/presenter_osc_channel_measure_dialog.h"
#include "presenters/presenter_osc_numeric_input.h"
#include "views/view_osc_channel_dialog.h"
#include "views/view_osc_toolbar.h"
#include "views/view_osc_wave_display.h"
#include <stdint.h>

static const float s_voltage_scales[] = {
    0.01f, 0.02f, 0.05f, 0.1f, 0.2f, 0.5f, 1.0f, 2.0f, 5.0f
};

static ui_channel_t selected_channel_or_default(void)
{
    ui_channel_t channel = osc_data_get_selected_channel();
    return channel < UI_CH_COUNT ? channel : UI_CH_1;
}

static float clamp_value(float value, float limit)
{
    if (value < -limit) return -limit;
    if (value > limit) return limit;
    return value;
}

static int nearest_voltage_index(float value)
{
    int best_index = 0;
    float best_delta = value > s_voltage_scales[0]
                           ? value - s_voltage_scales[0]
                           : s_voltage_scales[0] - value;
    for (int i = 1; i < (int)(sizeof(s_voltage_scales) / sizeof(s_voltage_scales[0])); i++) {
        float delta = value > s_voltage_scales[i]
                          ? value - s_voltage_scales[i]
                          : s_voltage_scales[i] - value;
        if (delta < best_delta) {
            best_delta = delta;
            best_index = i;
        }
    }
    return best_index;
}

static void apply_scale(ui_channel_t channel, float value)
{
    int index = nearest_voltage_index(value);
    float scale = s_voltage_scales[index];
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_VOLTAGE_SCALE,
                                channel, 0, scale, 0, 0);
    osc_data_set_voltage_scale(channel, scale);
    float offset = clamp_value(osc_data_get_voltage_offset(channel), scale * 5.0f);
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_VOLTAGE_OFFSET,
                                channel, 0, offset, 0, 0);
    osc_data_set_voltage_offset(channel, offset);
    view_osc_channel_dialog_update();
}

static void close_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED) {
        presenter_osc_numeric_input_force_cancel();
        presenter_osc_channel_dialog_close();
    }
}

static void tab_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    ui_channel_t channel = (ui_channel_t)(uintptr_t)lv_event_get_user_data(event);
    if (channel >= UI_CH_COUNT) return;

    presenter_osc_numeric_input_force_cancel();
    osc_data_set_selected_channel(channel);
    view_osc_channel_dialog_update();
}

static void numeric_value_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    presenter_osc_numeric_input_begin(
        (osc_numeric_input_target_t)(uintptr_t)lv_event_get_user_data(event),
        selected_channel_or_default());
}

static void display_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    bool enabled = (bool)(uintptr_t)lv_event_get_user_data(event);
    ui_channel_t channel = selected_channel_or_default();

    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_CHANNEL_ENABLED,
                                channel, 0, enabled ? 1.0f : 0.0f,
                                enabled ? 1 : 0, enabled ? 1U : 0U);
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_WAVEFORM_ENABLED,
                                channel, 0, enabled ? 1.0f : 0.0f,
                                enabled ? 1 : 0, enabled ? 1U : 0U);
    osc_data_set_ch_enabled(channel, enabled);
    osc_data_set_waveform_enabled(channel, enabled);
    view_osc_channel_dialog_update();
}

static void scale_step_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    int direction = (int)(intptr_t)lv_event_get_user_data(event);
    ui_channel_t channel = selected_channel_or_default();
    int index = nearest_voltage_index(osc_data_get_voltage_scale(channel)) + direction;
    int maximum = (int)(sizeof(s_voltage_scales) / sizeof(s_voltage_scales[0])) - 1;
    if (index < 0) index = 0;
    if (index > maximum) index = maximum;
    apply_scale(channel, s_voltage_scales[index]);
}

static void offset_step_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    int direction = (int)(intptr_t)lv_event_get_user_data(event);
    ui_channel_t channel = selected_channel_or_default();
    float scale = osc_data_get_voltage_scale(channel);
    float value = osc_data_get_voltage_offset(channel) + (float)direction * scale / 5.0f;
    value = clamp_value(value, scale * 5.0f);
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_VOLTAGE_OFFSET,
                                channel, 0, value, 0, 0);
    osc_data_set_voltage_offset(channel, value);
    view_osc_channel_dialog_update();
}

static void coupling_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    osc_coupling_t coupling = (osc_coupling_t)(uintptr_t)lv_event_get_user_data(event);
    if (coupling >= OSC_COUPLING_COUNT) return;
    ui_channel_t channel = selected_channel_or_default();
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_COUPLING,
                                channel, 0, 0.0f, (int32_t)coupling, (uint32_t)coupling);
    osc_data_set_coupling(channel, coupling);
    view_osc_channel_dialog_update();
}

static void probe_gain_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    ui_channel_t channel = selected_channel_or_default();
    model_osc_channel_dialog_toggle_probe_x10(channel);
    bool x10 = model_osc_channel_dialog_get_probe_x10(channel);
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC,
                                UI_BACKEND_CMD_OSC_SET_INPUT_RANGE,
                                channel, 0, x10 ? 10.0f : 1.0f,
                                x10 ? 10 : 1, x10 ? 10U : 1U);
    osc_data_set_probe_x10(channel, x10);
    view_osc_channel_dialog_update();
}

static void measure_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    ui_channel_t channel = selected_channel_or_default();
    presenter_osc_channel_dialog_close();
    presenter_osc_channel_measure_dialog_open(channel);
}

void presenter_osc_channel_dialog_open(ui_channel_t channel)
{
    if (channel >= UI_CH_COUNT) return;

    osc_data_set_selected_channel(channel);
    model_osc_toolbar_set_visible(true);
    view_osc_toolbar_set_visible(true);
    view_osc_toolbar_update();
    view_osc_wave_display_set_cursor_blocker(OSC_CURSOR_BLOCKER_CHANNEL_CONFIG, true);
    model_osc_channel_dialog_set_visible(true);
    view_osc_channel_dialog_update();
    view_osc_channel_dialog_set_visible(true);
}

void presenter_osc_channel_dialog_close(void)
{
    presenter_osc_numeric_input_force_cancel();
    model_osc_channel_dialog_set_visible(false);
    view_osc_channel_dialog_set_visible(false);
    view_osc_wave_display_set_cursor_blocker(OSC_CURSOR_BLOCKER_CHANNEL_CONFIG, false);
}

void presenter_osc_channel_dialog_refresh(void)
{
    if (model_osc_channel_dialog_get_visible()) view_osc_channel_dialog_update();
}

bool presenter_osc_channel_dialog_is_visible(void)
{
    return model_osc_channel_dialog_get_visible();
}

void event_init_osc_channel_dialog(void)
{
    lv_obj_add_event_cb(osc_channel_dialog_close_btn, close_event_cb, LV_EVENT_CLICKED, NULL);
    for (int i = 0; i < UI_CH_COUNT; i++) {
        lv_obj_add_event_cb(osc_channel_dialog_tabs[i], tab_event_cb, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)i);
    }
    lv_obj_add_event_cb(osc_channel_dialog_display_btns[0], display_event_cb, LV_EVENT_CLICKED,
                        (void *)(uintptr_t)false);
    lv_obj_add_event_cb(osc_channel_dialog_display_btns[1], display_event_cb, LV_EVENT_CLICKED,
                        (void *)(uintptr_t)true);
    lv_obj_add_event_cb(osc_channel_dialog_scale_dec_btn, scale_step_event_cb, LV_EVENT_CLICKED,
                        (void *)(intptr_t)-1);
    lv_obj_add_event_cb(osc_channel_dialog_scale_inc_btn, scale_step_event_cb, LV_EVENT_CLICKED,
                        (void *)(intptr_t)1);
    lv_obj_add_event_cb(osc_channel_dialog_offset_dec_btn, offset_step_event_cb, LV_EVENT_CLICKED,
                        (void *)(intptr_t)-1);
    lv_obj_add_event_cb(osc_channel_dialog_offset_inc_btn, offset_step_event_cb, LV_EVENT_CLICKED,
                        (void *)(intptr_t)1);
    lv_obj_add_event_cb(osc_channel_dialog_scale_value, numeric_value_event_cb, LV_EVENT_CLICKED,
                        (void *)(uintptr_t)OSC_NUMERIC_INPUT_VOLTAGE_SCALE);
    lv_obj_add_event_cb(osc_channel_dialog_offset_value, numeric_value_event_cb, LV_EVENT_CLICKED,
                        (void *)(uintptr_t)OSC_NUMERIC_INPUT_VOLTAGE_OFFSET);
    lv_obj_add_event_cb(osc_channel_dialog_probe_gain_btn, probe_gain_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(osc_channel_dialog_measure_btn, measure_event_cb, LV_EVENT_CLICKED, NULL);
    for (int i = 0; i < OSC_COUPLING_COUNT; i++) {
        lv_obj_add_event_cb(osc_channel_dialog_coupling_btns[i], coupling_event_cb, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)i);
    }
}
