#include "presenter_awg_config_modal.h"

#include "bridge/ui_backend_cmd.h"
#include "data/awg_data.h"
#include "models/model_awg_config_modal.h"
#include "presenters/presenter_awg_toolbar.h"
#include "views/view_awg_config_modal.h"
#include "views/view_osc_wave_display.h"
#include <stdint.h>

static void close_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED) presenter_awg_config_modal_close();
}

static ui_channel_t event_channel(lv_event_t *event)
{
    return (ui_channel_t)(uintptr_t)lv_event_get_user_data(event);
}

static void panel_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    ui_channel_t channel = event_channel(event);
    if (channel >= UI_CH_COUNT) return;

    presenter_awg_toolbar_cancel_numeric_input();
    awg_data_set_selected_channel(channel);
    view_awg_config_modal_update();
}

static void output_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    ui_channel_t channel = event_channel(event);
    if (channel >= UI_CH_COUNT) return;
    presenter_awg_toolbar_cancel_numeric_input();
    awg_data_set_selected_channel(channel);
    bool enabled = !awg_data_get_ch_enabled(channel);
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_AWG, UI_BACKEND_CMD_AWG_SET_CHANNEL_ENABLED,
                                channel, 0, enabled ? 1.0f : 0.0f,
                                enabled ? 1 : 0, enabled ? 1U : 0U);
    awg_data_set_ch_enabled(channel, enabled);
    view_awg_config_modal_update();
}

static void wave_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_VALUE_CHANGED) return;
    ui_channel_t channel = event_channel(event);
    if (channel >= UI_CH_COUNT) return;
    presenter_awg_toolbar_cancel_numeric_input();
    awg_wave_type_t wave = (awg_wave_type_t)lv_dropdown_get_selected(lv_event_get_target(event));
    if (wave >= AWG_WAVE_COUNT) return;
    awg_data_set_selected_channel(channel);
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_AWG, UI_BACKEND_CMD_AWG_SET_WAVE_TYPE,
                                channel, 0, 0.0f, (int32_t)wave, (uint32_t)wave);
    awg_data_set_wave_type(channel, wave);
    view_awg_config_modal_update();
}

static void numeric_field_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    uintptr_t data = (uintptr_t)lv_event_get_user_data(event);
    ui_channel_t channel = (ui_channel_t)(data >> 8);
    awg_numeric_input_target_t target = (awg_numeric_input_target_t)(data & 0xFFu);
    if (channel >= UI_CH_COUNT) return;
    if (target == AWG_NUMERIC_INPUT_FREQUENCY &&
        view_awg_config_modal_get_freq_mode(channel)) {
        target = AWG_NUMERIC_INPUT_PERIOD;
    } else if (target == AWG_NUMERIC_INPUT_AMPLITUDE &&
               view_awg_config_modal_get_level_mode(channel)) {
        target = AWG_NUMERIC_INPUT_HIGH;
    } else if (target == AWG_NUMERIC_INPUT_OFFSET &&
               view_awg_config_modal_get_level_mode(channel)) {
        target = AWG_NUMERIC_INPUT_LOW;
    }
    presenter_awg_toolbar_begin_numeric_input(channel, target);
}

static void bind_numeric_field(lv_obj_t *object, ui_channel_t channel,
                               awg_numeric_input_target_t target)
{
    uintptr_t data = ((uintptr_t)channel << 8) | (uintptr_t)target;
    lv_obj_add_event_cb(object, numeric_field_event_cb, LV_EVENT_CLICKED, (void *)data);
}

static void freq_mode_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    uintptr_t data = (uintptr_t)lv_event_get_user_data(event);
    ui_channel_t channel = (ui_channel_t)(data >> 8);
    bool period_mode = (data & 0xFFu) != 0;
    if (channel >= UI_CH_COUNT) return;
    presenter_awg_toolbar_cancel_numeric_input();
    awg_data_set_selected_channel(channel);
    view_awg_config_modal_set_freq_mode(channel, period_mode);
    presenter_awg_toolbar_set_numeric_context(channel,
                                              period_mode
                                                  ? AWG_NUMERIC_INPUT_PERIOD
                                                  : AWG_NUMERIC_INPUT_FREQUENCY);
}

static void level_mode_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    uintptr_t data = (uintptr_t)lv_event_get_user_data(event);
    ui_channel_t channel = (ui_channel_t)(data >> 8);
    bool high_low_mode = (data & 0xFFu) != 0;
    if (channel >= UI_CH_COUNT) return;
    presenter_awg_toolbar_cancel_numeric_input();
    awg_data_set_selected_channel(channel);
    view_awg_config_modal_set_level_mode(channel, high_low_mode);
}

void presenter_awg_config_modal_open(ui_channel_t channel)
{
    if (channel >= UI_CH_COUNT) return;

    awg_data_set_selected_channel(channel);
    view_osc_wave_display_set_cursor_blocker(OSC_CURSOR_BLOCKER_AWG_CONFIG, true);
    model_awg_config_modal_set_visible(true);
    view_awg_config_modal_set_visible(true);
    view_awg_config_modal_update();
}

void presenter_awg_config_modal_close(void)
{
    presenter_awg_toolbar_cancel_numeric_input();
    model_awg_config_modal_set_visible(false);
    view_awg_config_modal_set_visible(false);
    view_osc_wave_display_set_cursor_blocker(OSC_CURSOR_BLOCKER_AWG_CONFIG, false);
}

bool presenter_awg_config_modal_is_visible(void)
{
    return model_awg_config_modal_get_visible();
}

void event_init_awg_config_modal(void)
{
    lv_obj_add_event_cb(awg_config_modal_btn_close, close_event_cb, LV_EVENT_CLICKED, NULL);
    for (int i = 0; i < UI_CH_COUNT; i++) {
        lv_obj_add_event_cb(awg_config_modal_panels[i], panel_event_cb, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)i);
        lv_obj_add_event_cb(awg_config_modal_wave_btns[i], wave_event_cb, LV_EVENT_VALUE_CHANGED,
                            (void *)(uintptr_t)i);
        lv_obj_add_event_cb(awg_config_modal_output_btns[i], output_event_cb, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)i);
        bind_numeric_field(awg_config_modal_freq_values[i], (ui_channel_t)i,
                           AWG_NUMERIC_INPUT_FREQUENCY);
        bind_numeric_field(awg_config_modal_vpp_values[i], (ui_channel_t)i,
                           AWG_NUMERIC_INPUT_AMPLITUDE);
        bind_numeric_field(awg_config_modal_offset_values[i], (ui_channel_t)i,
                           AWG_NUMERIC_INPUT_OFFSET);
        bind_numeric_field(awg_config_modal_phase_values[i], (ui_channel_t)i,
                           AWG_NUMERIC_INPUT_PHASE);
        lv_obj_add_event_cb(awg_config_modal_freq_mode_btns[i][0], freq_mode_event_cb,
                            LV_EVENT_CLICKED, (void *)(uintptr_t)(i << 8));
        lv_obj_add_event_cb(awg_config_modal_freq_mode_btns[i][1], freq_mode_event_cb,
                            LV_EVENT_CLICKED, (void *)(uintptr_t)((i << 8) | 1));
        lv_obj_add_event_cb(awg_config_modal_level_mode_btns[i][0], level_mode_event_cb,
                            LV_EVENT_CLICKED, (void *)(uintptr_t)(i << 8));
        lv_obj_add_event_cb(awg_config_modal_level_mode_btns[i][1], level_mode_event_cb,
                            LV_EVENT_CLICKED, (void *)(uintptr_t)(i << 8));
        lv_obj_add_event_cb(awg_config_modal_level_mode_btns[i][2], level_mode_event_cb,
                            LV_EVENT_CLICKED, (void *)(uintptr_t)((i << 8) | 1));
        lv_obj_add_event_cb(awg_config_modal_level_mode_btns[i][3], level_mode_event_cb,
                            LV_EVENT_CLICKED, (void *)(uintptr_t)((i << 8) | 1));
    }
}
