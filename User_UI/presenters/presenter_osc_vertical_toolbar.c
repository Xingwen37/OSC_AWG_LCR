#include "presenter_osc_vertical_toolbar.h"

#include "data/osc_data.h"
#include "models/model_osc_vertical_toolbar.h"
#include "views/view_osc_numeric_keypad.h"
#include "views/view_osc_vertical_toolbar.h"
#include <stdint.h>

static const float s_voltage_scales[] = {
    0.01f, 0.02f, 0.05f, 0.1f, 0.2f, 0.5f, 1.0f, 2.0f, 5.0f
};

static ui_channel_t s_numeric_channel = UI_CH_1;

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
    osc_data_set_voltage_scale(ch, s_voltage_scales[idx]);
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
    osc_data_set_voltage_offset(ch, clamp_value(value, limit));
    view_osc_vertical_toolbar_update(NULL);
}

static void coupling_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    ui_channel_t ch = selected_channel_or_default();
    osc_data_set_coupling(ch, (osc_coupling_t)(uintptr_t)lv_event_get_user_data(e));
    view_osc_vertical_toolbar_update(NULL);
}

static void apply_voltage_scale(float value)
{
    int idx = nearest_voltage_index(value);
    osc_data_set_voltage_scale(s_numeric_channel, s_voltage_scales[idx]);

    float limit = s_voltage_scales[idx] * 5.0f;
    float offset = osc_data_get_voltage_offset(s_numeric_channel);
    osc_data_set_voltage_offset(s_numeric_channel, clamp_value(offset, limit));
    view_osc_vertical_toolbar_update(NULL);
}

static void apply_voltage_offset(float value)
{
    float limit = osc_data_get_voltage_scale(s_numeric_channel) * 5.0f;
    osc_data_set_voltage_offset(s_numeric_channel, clamp_value(value, limit));
    view_osc_vertical_toolbar_update(NULL);
}

static void scale_value_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    s_numeric_channel = selected_channel_or_default();
    osc_numeric_keypad_open("Voltage Scale", OSC_NUMERIC_KIND_VOLTAGE,
                            osc_data_get_voltage_scale(s_numeric_channel), apply_voltage_scale);
}

static void offset_value_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    s_numeric_channel = selected_channel_or_default();
    osc_numeric_keypad_open("Voltage Offset", OSC_NUMERIC_KIND_VOLTAGE,
                            osc_data_get_voltage_offset(s_numeric_channel), apply_voltage_offset);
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
    lv_obj_add_event_cb(osc_vertical_value_scale, scale_value_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(osc_vertical_value_offset, offset_value_event_cb, LV_EVENT_CLICKED, NULL);
}
