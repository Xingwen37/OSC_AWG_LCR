#include "presenter_osc_cursor_toolbar.h"

#include "data/osc_data.h"
#include "models/model_osc_cursor_toolbar.h"
#include "models/model_osc_toolbar.h"
#include "views/view_osc_cursor_toolbar.h"
#include "presenters/presenter_osc_wave_display.h"
#include <stdint.h>

static int s_trim_base_pixel[OSC_CURSOR_COUNT];
static osc_axis_t s_trim_axis[OSC_CURSOR_COUNT];
static bool s_trim_resetting;

static void reset_trim_slider(osc_cursor_t cursor)
{
    if (cursor >= OSC_CURSOR_COUNT) return;
    s_trim_resetting = true;
    lv_slider_set_value(osc_cursor_trim_slider[cursor], 0, LV_ANIM_OFF);
    s_trim_resetting = false;
}

static void reset_all_trim_sliders(void)
{
    for (int cursor = 0; cursor < OSC_CURSOR_COUNT; cursor++) {
        reset_trim_slider((osc_cursor_t)cursor);
    }
}

static void channel_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    ui_channel_t ch = (ui_channel_t)(uintptr_t)lv_event_get_user_data(e);
    osc_data_set_selected_channel(ch);
    reset_all_trim_sliders();
    view_osc_cursor_toolbar_update();
}

static void axis_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    int encoded = (int)(uintptr_t)lv_event_get_user_data(e);
    osc_cursor_t cursor = (osc_cursor_t)(encoded / OSC_AXIS_COUNT);
    osc_axis_t axis = (osc_axis_t)(encoded % OSC_AXIS_COUNT);
    ui_channel_t ch = osc_data_get_selected_channel();
    if (ch >= UI_CH_COUNT) return;

    osc_data_set_cursor_axis(ch, cursor, axis);
    reset_all_trim_sliders();
    view_osc_cursor_toolbar_update();
}

static void trim_slider_event_cb(lv_event_t *e)
{
    osc_cursor_t cursor = (osc_cursor_t)(uintptr_t)lv_event_get_user_data(e);
    if (cursor >= OSC_CURSOR_COUNT) return;

    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        ui_channel_t ch = osc_data_get_selected_channel();
        if (ch >= UI_CH_COUNT) return;
        s_trim_axis[cursor] = osc_data_get_cursor_axis(ch, cursor);
        if (s_trim_axis[cursor] >= OSC_AXIS_COUNT) s_trim_axis[cursor] = OSC_AXIS_X;
        s_trim_base_pixel[cursor] = presenter_osc_cursor_get_pixel(cursor, s_trim_axis[cursor]);
    } else if (code == LV_EVENT_VALUE_CHANGED) {
        if (s_trim_resetting) return;
        int delta = (int)lv_slider_get_value(osc_cursor_trim_slider[cursor]);
        presenter_osc_cursor_move_to_pixel(cursor, s_trim_axis[cursor],
                                           s_trim_base_pixel[cursor] + delta);
        view_osc_cursor_toolbar_update();
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        reset_trim_slider(cursor);
    }
}

void presenter_osc_cursor_toolbar_init(void)
{
    model_osc_cursor_toolbar_init();
}

void presenter_osc_cursor_toolbar_update(void)
{
    model_osc_cursor_toolbar_update();
}

void event_init_osc_cursor_toolbar_setting_btn(void)
{
    for (int ch = 0; ch < UI_CH_COUNT; ch++) {
        lv_obj_add_event_cb(osc_cursor_btn_ch[ch], channel_event_cb, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)ch);
    }

    for (int cursor = 0; cursor < OSC_CURSOR_COUNT; cursor++) {
        for (int axis = 0; axis < OSC_AXIS_COUNT; axis++) {
            int encoded = cursor * OSC_AXIS_COUNT + axis;
            lv_obj_add_event_cb(osc_cursor_btn_axis[cursor][axis], axis_event_cb,
                                LV_EVENT_CLICKED, (void *)(uintptr_t)encoded);
        }
        lv_obj_add_event_cb(osc_cursor_trim_slider[cursor], trim_slider_event_cb,
                            LV_EVENT_ALL, (void *)(uintptr_t)cursor);
    }
}
