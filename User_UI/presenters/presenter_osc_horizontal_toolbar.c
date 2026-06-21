#include "presenter_osc_horizontal_toolbar.h"

#include "data/osc_data.h"
#include "models/model_osc_horizontal_toolbar.h"
#include "views/view_osc_numeric_keypad.h"
#include "views/view_osc_horizontal_toolbar.h"
#include <stdint.h>

static const float s_time_scales[] = {
    0.000001f, 0.000002f, 0.000005f, 0.00001f,
    0.00002f, 0.00005f, 0.0001f, 0.0002f,
    0.0005f, 0.001f, 0.002f, 0.005f,
    0.01f, 0.02f, 0.05f, 0.1f
};

static float clamp_value(float value, float limit)
{
    if (value < -limit) return -limit;
    if (value > limit) return limit;
    return value;
}

static int nearest_time_index(float value)
{
    int best = 0;
    float best_delta = value > s_time_scales[0] ? value - s_time_scales[0] : s_time_scales[0] - value;
    for (int i = 1; i < (int)(sizeof(s_time_scales) / sizeof(s_time_scales[0])); i++) {
        float delta = value > s_time_scales[i] ? value - s_time_scales[i] : s_time_scales[i] - value;
        if (delta < best_delta) {
            best = i;
            best_delta = delta;
        }
    }
    return best;
}

static void time_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    int dir = (int)(intptr_t)lv_event_get_user_data(e);

    int idx = nearest_time_index(osc_data_get_time_scale()) + dir;
    int max = (int)(sizeof(s_time_scales) / sizeof(s_time_scales[0])) - 1;
    if (idx < 0) idx = 0;
    if (idx > max) idx = max;
    osc_data_set_time_scale(s_time_scales[idx]);
    view_osc_horizontal_toolbar_update(NULL);
}

static void pos_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    int dir = (int)(intptr_t)lv_event_get_user_data(e);

    float step = osc_data_get_time_scale() / 5.0f;
    float limit = osc_data_get_time_scale() * 5.0f;
    float value = osc_data_get_time_offset() + (float)dir * step;
    osc_data_set_time_offset(clamp_value(value, limit));
    view_osc_horizontal_toolbar_update(NULL);
}

static void acquire_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    osc_data_set_acquire_mode((osc_acquire_mode_t)(uintptr_t)lv_event_get_user_data(e));
    view_osc_horizontal_toolbar_update(NULL);
}

static void apply_time_scale(float value)
{
    int idx = nearest_time_index(value);
    osc_data_set_time_scale(s_time_scales[idx]);

    float limit = s_time_scales[idx] * 5.0f;
    osc_data_set_time_offset(clamp_value(osc_data_get_time_offset(), limit));
    view_osc_horizontal_toolbar_update(NULL);
}

static void apply_time_position(float value)
{
    float limit = osc_data_get_time_scale() * 5.0f;
    osc_data_set_time_offset(clamp_value(value, limit));
    view_osc_horizontal_toolbar_update(NULL);
}

static void time_value_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    osc_numeric_keypad_open("Time / div", OSC_NUMERIC_KIND_TIME,
                            osc_data_get_time_scale(), apply_time_scale);
}

static void pos_value_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    osc_numeric_keypad_open("Time Position", OSC_NUMERIC_KIND_TIME,
                            osc_data_get_time_offset(), apply_time_position);
}

void presenter_osc_horizontal_toolbar_init(lv_obj_t *parent)
{
    model_osc_horizontal_toolbar_init();
    view_create_osc_toolbar_horizontal(parent);
}

void presenter_osc_horizontal_toolbar_update(void)
{
    model_osc_horizontal_toolbar_update();
}

void event_init_osc_horizontal_toolbar(void)
{
    lv_obj_add_event_cb(osc_horizontal_btn_time_dec, time_event_cb, LV_EVENT_CLICKED, (void *)(intptr_t)-1);
    lv_obj_add_event_cb(osc_horizontal_btn_time_inc, time_event_cb, LV_EVENT_CLICKED, (void *)(intptr_t)1);
    lv_obj_add_event_cb(osc_horizontal_btn_pos_dec, pos_event_cb, LV_EVENT_CLICKED, (void *)(intptr_t)-1);
    lv_obj_add_event_cb(osc_horizontal_btn_pos_inc, pos_event_cb, LV_EVENT_CLICKED, (void *)(intptr_t)1);
    for (int i = 0; i < OSC_ACQUIRE_COUNT; i++) {
        lv_obj_add_event_cb(osc_horizontal_btn_acquire[i], acquire_event_cb, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)i);
    }
    lv_obj_add_event_cb(osc_horizontal_value_time, time_value_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(osc_horizontal_value_pos, pos_value_event_cb, LV_EVENT_CLICKED, NULL);
}
