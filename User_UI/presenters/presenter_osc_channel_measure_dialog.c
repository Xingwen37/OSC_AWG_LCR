#include "presenter_osc_channel_measure_dialog.h"

#include "bridge/ui_backend_cmd.h"
#include "common/ui_osc_meta.h"
#include "data/osc_data.h"
#include "models/model_osc_channel_measure_dialog.h"
#include "views/view_osc_channel_measure_dialog.h"
#include "views/view_osc_wave_display.h"
#include <stdint.h>

static const int16_t s_item_mask_index[OSC_MEASURE_TAB_COUNT][OSC_CHANNEL_MEASURE_ITEM_COUNT] = {
    {
        OSC_MEAS_BTN_V_MAX, OSC_MEAS_BTN_V_MIN, OSC_MEAS_BTN_V_PP, -1, -1, -1,
        -1, -1, -1, OSC_MEAS_BTN_V_AVG, -1, -1,
        -1, -1, -1, -1, -1, -1
    },
    {
        -1, OSC_MEAS_BTN_FREQ, OSC_MEAS_BTN_UP_TIME, OSC_MEAS_BTN_DOWN_TIME, -1, -1,
        OSC_MEAS_BTN_DUTY, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1
    },
    {
        -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1
    },
};

static ui_channel_t selected_channel_or_default(void)
{
    ui_channel_t channel = osc_data_get_selected_channel();
    return channel < UI_CH_COUNT ? channel : UI_CH_1;
}

static void close_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED) presenter_osc_channel_measure_dialog_close();
}

static void clear_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    ui_channel_t channel = selected_channel_or_default();
    if (osc_data_get_meas_types(channel) == OSC_MEAS_NONE) return;
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_MEAS_TYPES,
                                channel, 0, 0.0f, 0, OSC_MEAS_NONE);
    osc_data_set_meas_types(channel, OSC_MEAS_NONE);
    view_osc_channel_measure_dialog_update();
}

static void tab_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    osc_measure_tab_t tab = (osc_measure_tab_t)(uintptr_t)lv_event_get_user_data(event);
    if (tab >= OSC_MEASURE_TAB_COUNT) return;
    model_osc_channel_measure_dialog_set_tab(tab);
    view_osc_channel_measure_dialog_update();
}

static void source_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    ui_channel_t channel = (ui_channel_t)(uintptr_t)lv_event_get_user_data(event);
    if (channel >= UI_CH_COUNT) return;
    osc_data_set_selected_channel(channel);
    view_osc_channel_measure_dialog_update();
}

static void measure_item_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    int item_index = (int)(intptr_t)lv_event_get_user_data(event);
    if (item_index < 0 || item_index >= OSC_CHANNEL_MEASURE_ITEM_COUNT) return;

    osc_measure_tab_t tab = model_osc_channel_measure_dialog_get_tab();
    if (tab >= OSC_MEASURE_TAB_COUNT) return;

    int16_t meta_index = s_item_mask_index[tab][item_index];
    if (meta_index < 0 || meta_index >= OSC_MEAS_BTN_COUNT) return;

    ui_channel_t channel = selected_channel_or_default();
    uint16_t current = osc_data_get_meas_types(channel);
    uint16_t mask = OSC_MEAS_META[meta_index].mask;
    uint16_t next = (current & mask) ? (current & ~mask) : (current | mask);
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_MEAS_TYPES,
                                channel, 0, 0.0f, (int32_t)next, (uint32_t)next);
    osc_data_set_meas_types(channel, next);
    view_osc_channel_measure_dialog_update();
}

void presenter_osc_channel_measure_dialog_open(ui_channel_t channel)
{
    if (channel >= UI_CH_COUNT) channel = UI_CH_1;
    osc_data_set_selected_channel(channel);
    view_osc_wave_display_set_cursor_blocker(OSC_CURSOR_BLOCKER_MEASURE_CONFIG, true);
    model_osc_channel_measure_dialog_set_visible(true);
    view_osc_channel_measure_dialog_update();
    view_osc_channel_measure_dialog_set_visible(true);
}

void presenter_osc_channel_measure_dialog_close(void)
{
    model_osc_channel_measure_dialog_set_visible(false);
    view_osc_channel_measure_dialog_set_visible(false);
    view_osc_wave_display_set_cursor_blocker(OSC_CURSOR_BLOCKER_MEASURE_CONFIG, false);
}

bool presenter_osc_channel_measure_dialog_is_visible(void)
{
    return model_osc_channel_measure_dialog_get_visible();
}

void event_init_osc_channel_measure_dialog(void)
{
    lv_obj_add_event_cb(osc_channel_measure_dialog_close_btn, close_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(osc_channel_measure_dialog_clear_btn, clear_event_cb, LV_EVENT_CLICKED, NULL);

    for (int i = 0; i < OSC_MEASURE_TAB_COUNT; i++) {
        lv_obj_add_event_cb(osc_channel_measure_dialog_tabs[i], tab_event_cb, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)i);
    }
    for (int ch = 0; ch < UI_CH_COUNT; ch++) {
        lv_obj_add_event_cb(osc_channel_measure_dialog_source_a_btns[ch], source_event_cb,
                            LV_EVENT_CLICKED, (void *)(uintptr_t)ch);
        lv_obj_add_event_cb(osc_channel_measure_dialog_source_b_btns[ch], source_event_cb,
                            LV_EVENT_CLICKED, (void *)(uintptr_t)ch);
    }
    for (int i = 0; i < OSC_CHANNEL_MEASURE_ITEM_COUNT; i++) {
        lv_obj_add_event_cb(osc_channel_measure_dialog_items[i], measure_item_event_cb,
                            LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }
}
