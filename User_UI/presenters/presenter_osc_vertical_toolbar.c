#include "presenter_osc_vertical_toolbar.h"

#include "bridge/ui_backend_cmd.h"
#include "data/osc_data.h"
#include "models/model_osc_vertical_toolbar.h"
#include "views/view_osc_vertical_toolbar.h"
#include "presenters/presenter_osc_numeric_input.h"
#include <stdint.h>

static const float s_voltage_scales[] = {
    0.01f, 0.02f, 0.05f, 0.1f, 0.2f, 0.5f, 1.0f, 2.0f, 5.0f
};

static float clamp_value(float value, float limit)
{
    if (value < -limit) return -limit;
    if (value > limit) return limit;
    return value;
}

static int nearest_voltage_index(float value)
{
    int best = 0;
    float best_delta = value > s_voltage_scales[0] ? value - s_voltage_scales[0] : s_voltage_scales[0] - value;
    for (int i = 1; i < (int)(sizeof(s_voltage_scales) / sizeof(s_voltage_scales[0])); i++) {
        float delta = value > s_voltage_scales[i] ? value - s_voltage_scales[i] : s_voltage_scales[i] - value;
        if (delta < best_delta) {
            best = i;
            best_delta = delta;
        }
    }
    return best;
}

static ui_channel_t selected_channel_or_default(void)
{
    ui_channel_t ch = osc_data_get_selected_channel();
    return ch < UI_CH_COUNT ? ch : UI_CH_1;
}

static void ch_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    osc_data_set_selected_channel((ui_channel_t)(uintptr_t)lv_event_get_user_data(e));
    view_osc_vertical_toolbar_update(NULL);
}

static void scale_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    int dir = (int)(intptr_t)lv_event_get_user_data(e);
    ui_channel_t ch = selected_channel_or_default();

    int idx = nearest_voltage_index(osc_data_get_voltage_scale(ch)) + dir;
    int max = (int)(sizeof(s_voltage_scales) / sizeof(s_voltage_scales[0])) - 1;
    if (idx < 0) idx = 0;
    if (idx > max) idx = max;
    float scale = s_voltage_scales[idx];
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_VOLTAGE_SCALE,
                                ch, 0, scale, 0, 0);
    osc_data_set_voltage_scale(ch, scale);
    view_osc_vertical_toolbar_update(NULL);
}

static void offset_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    int dir = (int)(intptr_t)lv_event_get_user_data(e);
    ui_channel_t ch = selected_channel_or_default();

    float step = osc_data_get_voltage_scale(ch) / 5.0f;
    float limit = osc_data_get_voltage_scale(ch) * 5.0f;
    float value = osc_data_get_voltage_offset(ch) + (float)dir * step;
    value = clamp_value(value, limit);
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_VOLTAGE_OFFSET,
                                ch, 0, value, 0, 0);
    osc_data_set_voltage_offset(ch, value);
    view_osc_vertical_toolbar_update(NULL);
}

static void numeric_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    ui_channel_t ch = osc_data_get_selected_channel();
    if (ch >= UI_CH_COUNT) ch = UI_CH_1;
    presenter_osc_numeric_input_begin(
        (osc_numeric_input_target_t)(uintptr_t)lv_event_get_user_data(e), ch);
}

static void coupling_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    ui_channel_t ch = selected_channel_or_default();
    osc_coupling_t coupling = (osc_coupling_t)(uintptr_t)lv_event_get_user_data(e);
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_COUPLING,
                                ch, 0, 0.0f, (int32_t)coupling, (uint32_t)coupling);
    osc_data_set_coupling(ch, coupling);
    view_osc_vertical_toolbar_update(NULL);
}

void presenter_osc_vertical_toolbar_init(lv_obj_t *parent)
{
    model_osc_vertical_toolbar_init();
    view_create_osc_toolbar_vertical(parent);
}

void presenter_osc_vertical_toolbar_update(void)
{
    model_osc_vertical_toolbar_update();
}

void event_init_osc_vertical_toolbar(void)
{
    lv_obj_add_event_cb(osc_vertical_value_offset, numeric_event_cb, LV_EVENT_CLICKED,
                        (void *)(uintptr_t)OSC_NUMERIC_INPUT_VOLTAGE_OFFSET);
    lv_obj_add_event_cb(osc_vertical_value_scale, numeric_event_cb, LV_EVENT_CLICKED,
                        (void *)(uintptr_t)OSC_NUMERIC_INPUT_VOLTAGE_SCALE);
    lv_obj_add_event_cb(osc_vertical_btn_ch[UI_CH_1], ch_event_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)UI_CH_1);
    lv_obj_add_event_cb(osc_vertical_btn_ch[UI_CH_2], ch_event_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)UI_CH_2);
    lv_obj_add_event_cb(osc_vertical_btn_scale_dec, scale_event_cb, LV_EVENT_CLICKED, (void *)(intptr_t)-1);
    lv_obj_add_event_cb(osc_vertical_btn_scale_inc, scale_event_cb, LV_EVENT_CLICKED, (void *)(intptr_t)1);
    lv_obj_add_event_cb(osc_vertical_btn_offset_dec, offset_event_cb, LV_EVENT_CLICKED, (void *)(intptr_t)-1);
    lv_obj_add_event_cb(osc_vertical_btn_offset_inc, offset_event_cb, LV_EVENT_CLICKED, (void *)(intptr_t)1);
    for (int i = 0; i < OSC_COUPLING_COUNT; i++) {
        lv_obj_add_event_cb(osc_vertical_btn_coupling[i], coupling_event_cb, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)i);
    }
}
