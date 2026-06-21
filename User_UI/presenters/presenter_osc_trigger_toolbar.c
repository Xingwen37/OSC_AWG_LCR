#include "presenter_osc_trigger_toolbar.h"

#include "data/osc_data.h"
#include "models/model_osc_trigger_toolbar.h"
#include "views/view_osc_numeric_keypad.h"
#include "views/view_osc_trigger_toolbar.h"
#include <stdint.h>

static ui_channel_t trigger_source_channel(void)
{
    return osc_data_get_trigger_source() == OSC_TRIGGER_SOURCE_CH2 ? UI_CH_2 : UI_CH_1;
}

static ui_channel_t s_numeric_channel = UI_CH_1;

static float clamp_value(float value, float limit)
{
    if (value < -limit) return -limit;
    if (value > limit) return limit;
    return value;
}

static void mode_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    osc_data_set_trigger_mode((osc_trigger_mode_t)(uintptr_t)lv_event_get_user_data(e));
    view_osc_trigger_toolbar_update(NULL);
}

static void source_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    osc_data_set_trigger_source((osc_trigger_source_t)(uintptr_t)lv_event_get_user_data(e));
    view_osc_trigger_toolbar_update(NULL);
}

static void slope_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    osc_data_set_trigger_slope((osc_trigger_slope_t)(uintptr_t)lv_event_get_user_data(e));
    view_osc_trigger_toolbar_update(NULL);
}

static void level_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    int dir = (int)(intptr_t)lv_event_get_user_data(e);
    ui_channel_t ch = trigger_source_channel();
    float step = osc_data_get_voltage_scale(ch) / 5.0f;
    float limit = osc_data_get_voltage_scale(ch) * 5.0f;
    float value = osc_data_get_trigger_level(ch) + (float)dir * step;
    osc_data_set_trigger_level(ch, clamp_value(value, limit));
    view_osc_trigger_toolbar_update(NULL);
}

static void apply_trigger_level(float value)
{
    float limit = osc_data_get_voltage_scale(s_numeric_channel) * 5.0f;
    osc_data_set_trigger_level(s_numeric_channel, clamp_value(value, limit));
    view_osc_trigger_toolbar_update(NULL);
}

static void level_value_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    s_numeric_channel = trigger_source_channel();
    osc_numeric_keypad_open("Trigger Level", OSC_NUMERIC_KIND_VOLTAGE,
                            osc_data_get_trigger_level(s_numeric_channel), apply_trigger_level);
}

void presenter_osc_trigger_toolbar_init(lv_obj_t *parent)
{
    model_osc_trigger_toolbar_init();
    view_create_osc_toolbar_trigger(parent);
}

void presenter_osc_trigger_toolbar_update(void)
{
    model_osc_trigger_toolbar_update();
}

void event_init_osc_trigger_toolbar(void)
{
    for (int i = 0; i < OSC_TRIGGER_MODE_COUNT; i++) {
        lv_obj_add_event_cb(osc_trigger_btn_mode[i], mode_event_cb, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)i);
    }
    for (int i = 0; i < OSC_TRIGGER_SOURCE_COUNT; i++) {
        lv_obj_add_event_cb(osc_trigger_btn_source[i], source_event_cb, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)i);
    }
    for (int i = 0; i < OSC_TRIGGER_SLOPE_COUNT; i++) {
        lv_obj_add_event_cb(osc_trigger_btn_slope[i], slope_event_cb, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)i);
    }
    lv_obj_add_event_cb(osc_trigger_btn_level_dec, level_event_cb, LV_EVENT_CLICKED, (void *)(intptr_t)-1);
    lv_obj_add_event_cb(osc_trigger_btn_level_inc, level_event_cb, LV_EVENT_CLICKED, (void *)(intptr_t)1);
    lv_obj_add_event_cb(osc_trigger_value_level, level_value_event_cb, LV_EVENT_CLICKED, NULL);
}
