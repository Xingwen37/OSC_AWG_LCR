#include "presenter_osc_trigger_toolbar.h"

#include "bridge/ui_backend_cmd.h"
#include "data/osc_data.h"
#include "models/model_osc_trigger_toolbar.h"
#include "views/view_osc_trigger_toolbar.h"
#include "presenters/presenter_osc_numeric_input.h"
#include <stdint.h>

static ui_channel_t trigger_source_channel(void)
{
    return osc_data_get_trigger_source() == OSC_TRIGGER_SOURCE_CH2 ? UI_CH_2 : UI_CH_1;
}

static float clamp_value(float value, float limit)
{
    if (value < -limit) return -limit;
    if (value > limit) return limit;
    return value;
}

static void mode_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    osc_trigger_mode_t mode = osc_data_get_trigger_mode() == OSC_TRIGGER_MODE_AUTO ?
                              OSC_TRIGGER_MODE_NORMAL : OSC_TRIGGER_MODE_AUTO;
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_TRIGGER_MODE,
                                UI_CH_NONE, 0, 0.0f, (int32_t)mode, (uint32_t)mode);
    osc_data_set_trigger_mode(mode);
    view_osc_trigger_toolbar_update(NULL);
}

static void source_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    osc_trigger_source_t source = osc_data_get_trigger_source() == OSC_TRIGGER_SOURCE_CH1 ?
                                  OSC_TRIGGER_SOURCE_CH2 : OSC_TRIGGER_SOURCE_CH1;
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_TRIGGER_SOURCE,
                                source == OSC_TRIGGER_SOURCE_CH2 ? UI_CH_2 : UI_CH_1,
                                0, 0.0f, (int32_t)source, (uint32_t)source);
    osc_data_set_trigger_source(source);
    view_osc_trigger_toolbar_update(NULL);
}

static void slope_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    (void)lv_event_get_user_data(e);
    osc_trigger_slope_t slope = osc_data_get_trigger_slope();
    slope = slope == OSC_TRIGGER_SLOPE_RISING ? OSC_TRIGGER_SLOPE_FALLING
                                              : OSC_TRIGGER_SLOPE_RISING;
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_TRIGGER_SLOPE,
                                UI_CH_NONE, 0, 0.0f, (int32_t)slope, (uint32_t)slope);
    osc_data_set_trigger_slope(slope);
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
    value = clamp_value(value, limit);
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_TRIGGER_LEVEL,
                                ch, 0, value, 0, 0);
    osc_data_set_trigger_level(ch, value);
    view_osc_trigger_toolbar_update(NULL);
}

static void numeric_level_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    presenter_osc_numeric_input_begin(OSC_NUMERIC_INPUT_TRIGGER_LEVEL,
                                      trigger_source_channel());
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
    lv_obj_add_event_cb(osc_trigger_value_level, numeric_level_event_cb, LV_EVENT_CLICKED, NULL);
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
}
