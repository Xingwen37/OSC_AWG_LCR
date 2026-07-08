#include "view_osc_toolbar.h"

#include "../common/ui_units.h"
#include "bridge/ui_backend_cmd.h"
#include "../models/model_osc_toolbar.h"
#include "../presenters/presenter_osc_channel_measure_dialog.h"
#include "../presenters/presenter_osc_horizontal_toolbar.h"
#include "../presenters/presenter_osc_wave_display.h"
#include "../presenters/presenter_osc_trigger_toolbar.h"
#include "../presenters/presenter_osc_vertical_toolbar.h"
#include "../presenters/presenter_osc_numeric_input.h"
#include "../views/view_osc_wave_display.h"
#include "core/ui_module.h"
#include "data/osc_data.h"
#include "view_osc_cursor_toolbar.h"
#include "view_osc_channel_dialog.h"
#include "view_osc_horizontal_toolbar.h"
#include "view_osc_trigger_toolbar.h"
#include "view_osc_vertical_toolbar.h"
#include <stdio.h>
#include <string.h>

extern void event_init_osc_cursor_toolbar_setting_btn(void);

lv_obj_t *view_osc_toolbar;
lv_obj_t *osc_toolbar_vertical;
lv_obj_t *osc_toolbar_horizontal;
lv_obj_t *osc_toolbar_trigger;
lv_obj_t *osc_numeric_digit_btns[10];
lv_obj_t *osc_numeric_sign_btn;
lv_obj_t *osc_numeric_decimal_btn;
lv_obj_t *osc_numeric_unit_dropdown;
lv_obj_t *osc_numeric_delete_btn;
lv_obj_t *osc_numeric_cancel_btn;
lv_obj_t *osc_numeric_enter_btn;

#define OSC_SETTINGS_PANEL_X      595
#define OSC_SETTINGS_PANEL_Y      2
#define OSC_SETTINGS_PANEL_W      200
#define OSC_SETTINGS_PANEL_H      418

static lv_obj_t *quick_btn_single;
static lv_obj_t *quick_btn_auto;
static lv_obj_t *quick_btn_run;
static lv_obj_t *quick_btn_clear;
static lv_obj_t *quick_btn_default;
static lv_obj_t *quick_btn_measure;
static lv_obj_t *quick_btn_cursor;
static lv_obj_t *quick_run_label;
static lv_obj_t *quick_status_label;
static lv_obj_t *s_normal_layer;
static lv_obj_t *s_numeric_layer;
static lv_obj_t *s_numeric_title;
static lv_obj_t *s_numeric_value;
static lv_obj_t *s_numeric_status;
static osc_numeric_input_target_t s_highlight_target;
static ui_channel_t s_highlight_channel = UI_CH_1;
static uint32_t s_single_cmd_seq;
static uint32_t s_auto_cmd_seq;

volatile uint32_t g_osc_toolbar_event_init_count;
volatile uint32_t g_osc_toolbar_single_click_count;
volatile uint32_t g_osc_toolbar_single_submit_result;
volatile uint32_t g_osc_toolbar_single_cmd_seq;
volatile uint32_t g_osc_toolbar_single_pending_block_count;

static void set_numeric_source_highlight(osc_numeric_input_target_t target,
                                         ui_channel_t channel, bool active)
{
    uint32_t color = channel == UI_CH_2 ? UI_OSC_COLOR_CH2 : UI_OSC_COLOR_CH1;
    lv_color_t border = lv_color_hex(active ? color : 0x666675);
    lv_obj_t *toolbar_value = NULL;
    if (target == OSC_NUMERIC_INPUT_VOLTAGE_OFFSET) toolbar_value = osc_vertical_value_offset;
    else if (target == OSC_NUMERIC_INPUT_TIME_OFFSET) toolbar_value = osc_horizontal_value_pos;
    else if (target == OSC_NUMERIC_INPUT_TRIGGER_LEVEL) toolbar_value = osc_trigger_value_level;
    else if (target == OSC_NUMERIC_INPUT_VOLTAGE_SCALE) toolbar_value = osc_vertical_value_scale;
    else if (target == OSC_NUMERIC_INPUT_TIME_SCALE) toolbar_value = osc_horizontal_value_time;
    if (toolbar_value) lv_obj_set_style_border_color(toolbar_value, border, 0);

    if (target == OSC_NUMERIC_INPUT_VOLTAGE_OFFSET && osc_channel_dialog_offset_value)
        lv_obj_set_style_border_color(osc_channel_dialog_offset_value,
                                      lv_color_hex(active ? color : 0x65747B), 0);
    if (target == OSC_NUMERIC_INPUT_VOLTAGE_SCALE && osc_channel_dialog_scale_value)
        lv_obj_set_style_border_color(osc_channel_dialog_scale_value,
                                      lv_color_hex(active ? color : 0x65747B), 0);
}

static lv_obj_t *create_quick_button(lv_obj_t *parent, const char *text,
                                     int32_t x, int32_t y, int32_t w, int32_t h);

static lv_obj_t *create_numeric_button(lv_obj_t *parent, const char *text,
                                       int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *button = create_quick_button(parent, text, x, y, w, h);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x202329), 0);
    lv_obj_set_style_border_color(button, lv_color_hex(0x3B454C), 0);
    return button;
}

static void create_numeric_layer(lv_obj_t *parent)
{
    s_numeric_layer = lv_obj_create(parent);
    lv_obj_set_size(s_numeric_layer, 198, 416);
    lv_obj_set_pos(s_numeric_layer, 0, 0);
    lv_obj_set_style_bg_color(s_numeric_layer, lv_color_hex(0x17191D), 0);
    lv_obj_set_style_border_width(s_numeric_layer, 0, 0);
    lv_obj_set_style_pad_all(s_numeric_layer, 0, 0);
    lv_obj_remove_flag(s_numeric_layer, LV_OBJ_FLAG_SCROLLABLE);

    s_numeric_title = lv_label_create(s_numeric_layer);
    lv_obj_set_pos(s_numeric_title, 8, 10);
    lv_obj_set_width(s_numeric_title, 182);
    lv_obj_set_style_text_align(s_numeric_title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(s_numeric_title, lv_color_hex(0xD8E0E4), 0);
    lv_obj_set_style_text_font(s_numeric_title, &lv_font_montserrat_12, 0);

    s_numeric_value = lv_label_create(s_numeric_layer);
    lv_obj_set_pos(s_numeric_value, 8, 32);
    lv_obj_set_size(s_numeric_value, 182, 34);
    lv_obj_set_style_bg_color(s_numeric_value, lv_color_hex(0x101418), 0);
    lv_obj_set_style_bg_opa(s_numeric_value, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_numeric_value, 1, 0);
    lv_obj_set_style_border_color(s_numeric_value, lv_color_hex(0x53616A), 0);
    lv_obj_set_style_radius(s_numeric_value, 4, 0);
    lv_obj_set_style_pad_top(s_numeric_value, 8, 0);
    lv_obj_set_style_text_align(s_numeric_value, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(s_numeric_value, &lv_font_montserrat_16, 0);

    static const char *keys[4][3] = {{"7","8","9"},{"4","5","6"},
                                     {"1","2","3"},{"+/-","0","."}};
    for (int row = 0; row < 4; row++) for (int col = 0; col < 3; col++) {
        const char *text = keys[row][col];
        lv_obj_t *button = create_numeric_button(s_numeric_layer, text,
                                                  12 + col * 42, 78 + row * 42,
                                                  36, 34);
        if (text[0] >= '0' && text[0] <= '9' && !text[1])
            osc_numeric_digit_btns[text[0] - '0'] = button;
        else if (text[0] == '+') osc_numeric_sign_btn = button;
        else osc_numeric_decimal_btn = button;
    }
    osc_numeric_unit_dropdown = lv_dropdown_create(s_numeric_layer);
    lv_obj_set_pos(osc_numeric_unit_dropdown, 140, 78);
    lv_obj_set_size(osc_numeric_unit_dropdown, 48, 34);
    lv_obj_set_style_bg_color(osc_numeric_unit_dropdown, lv_color_hex(0x222A31), 0);
    lv_obj_set_style_border_width(osc_numeric_unit_dropdown, 1, 0);
    lv_obj_set_style_border_color(osc_numeric_unit_dropdown, lv_color_hex(0x53616A), 0);
    lv_obj_set_style_text_font(osc_numeric_unit_dropdown, &lv_font_montserrat_12, 0);
    lv_obj_set_style_pad_left(osc_numeric_unit_dropdown, 4, 0);
    lv_obj_set_style_pad_right(osc_numeric_unit_dropdown, 4, 0);
    lv_dropdown_set_symbol(osc_numeric_unit_dropdown, NULL);
    osc_numeric_delete_btn = create_numeric_button(s_numeric_layer, "Del", 140, 120, 48, 34);
    osc_numeric_cancel_btn = create_numeric_button(s_numeric_layer, "Cancel", 140, 162, 48, 34);
    osc_numeric_enter_btn = create_numeric_button(s_numeric_layer, "Enter", 140, 204, 48, 34);
    lv_obj_set_style_text_color(lv_obj_get_child(osc_numeric_cancel_btn, 0), lv_color_hex(0xF0B4B4), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(osc_numeric_enter_btn, 0), lv_color_hex(UI_BTN_COLOR_RUN), 0);

    s_numeric_status = lv_label_create(s_numeric_layer);
    lv_obj_set_pos(s_numeric_status, 10, 260);
    lv_obj_set_size(s_numeric_status, 178, 70);
    lv_label_set_long_mode(s_numeric_status, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(s_numeric_status, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(s_numeric_status, lv_color_hex(0xAEB7BD), 0);
    lv_obj_set_style_text_font(s_numeric_status, &lv_font_montserrat_12, 0);
    lv_obj_add_flag(s_numeric_layer, LV_OBJ_FLAG_HIDDEN);
}

static lv_obj_t *create_quick_button(lv_obj_t *parent, const char *text,
                                     int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x25252D), 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(0x4A4A58), 0);
    lv_obj_set_style_shadow_opa(btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(btn, 3, 0);
    lv_obj_set_style_pad_all(btn, 0, 0);
    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(label, w - 4);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xF0F0FA), 0);
    lv_obj_center(label);
    return btn;
}

static void quick_single_event_cb(lv_event_t *e)
{
    ui_backend_cmd_status_t cmd_status;
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    g_osc_toolbar_single_click_count++;
    if (s_single_cmd_seq != 0U &&
        ui_backend_cmd_status(s_single_cmd_seq, &cmd_status) &&
        cmd_status.state == UI_BACKEND_CMD_PENDING) {
        g_osc_toolbar_single_pending_block_count++;
        return;
    }

    if (osc_data_get_running()) {
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_RUNNING,
                                    UI_CH_NONE, 0, 0.0f, 0, 0U);
        osc_data_set_running(false);
        osc_data_set_acq_status(OSC_ACQ_STATUS_READY);
    }

    g_osc_toolbar_single_submit_result =
        (uint32_t)ui_backend_cmd_submit_value_tracked(UI_BACKEND_DOMAIN_OSC,
                                                      UI_BACKEND_CMD_OSC_SINGLE,
                                                      UI_CH_NONE, 0, 0.0f,
                                                      (int32_t)OSC_TRIGGER_MODE_SINGLE,
                                                      (uint32_t)OSC_TRIGGER_MODE_SINGLE,
                                                      &s_single_cmd_seq);
    g_osc_toolbar_single_cmd_seq = s_single_cmd_seq;
    osc_data_set_trigger_mode(OSC_TRIGGER_MODE_SINGLE);
    view_osc_toolbar_update();
}

static void quick_auto_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    ui_channel_t selected = osc_data_get_selected_channel();
    ui_channel_t channel = selected < UI_CH_COUNT ? selected : UI_CH_1;

    if (osc_data_get_running()) {
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_RUNNING,
                                    UI_CH_NONE, 0, 0.0f, 0, 0U);
        osc_data_set_running(false);
    }

    ui_backend_cmd_submit_value_tracked(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_AUTO,
                                        channel, 0, 0.0f,
                                        (int32_t)OSC_TRIGGER_MODE_AUTO,
                                        (uint32_t)OSC_TRIGGER_MODE_AUTO,
                                        &s_auto_cmd_seq);
    osc_data_set_acq_status(OSC_ACQ_STATUS_RUNNING);
    view_osc_toolbar_update();
}

static void quick_run_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    bool running = !osc_data_get_running();
    if (running) {
        ui_channel_t selected = osc_data_get_selected_channel();
        osc_trigger_source_t source = selected == UI_CH_2 ?
                                      OSC_TRIGGER_SOURCE_CH2 : OSC_TRIGGER_SOURCE_CH1;
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC,
                                    UI_BACKEND_CMD_OSC_SET_TRIGGER_SOURCE,
                                    selected, 0, 0.0f, (int32_t)source,
                                    (uint32_t)source);
        osc_data_set_trigger_source(source);
    }
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_RUNNING,
                                UI_CH_NONE, 0, running ? 1.0f : 0.0f,
                                running ? 1 : 0, running ? 1U : 0U);
    s_single_cmd_seq = 0U;
    s_auto_cmd_seq = 0U;
    osc_data_set_running(running);
    osc_data_set_acq_status(running ? OSC_ACQ_STATUS_RUNNING : OSC_ACQ_STATUS_READY);
    view_osc_toolbar_update();
}

static void quick_clear_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_CLEAR,
                                UI_CH_NONE, 0, 0.0f, 0, 0);
    s_single_cmd_seq = 0U;
    s_auto_cmd_seq = 0U;
    osc_data_set_running(false);
    osc_data_set_acq_status(OSC_ACQ_STATUS_READY);
    view_osc_toolbar_update();
}

static void quick_default_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_DEFAULT,
                                UI_CH_NONE, 0, 0.0f, 0, 0);
    s_single_cmd_seq = 0U;
    s_auto_cmd_seq = 0U;
    osc_data_set_trigger_mode(OSC_TRIGGER_MODE_AUTO);
    osc_data_set_trigger_slope(OSC_TRIGGER_SLOPE_RISING);
    osc_data_set_running(false);
    osc_data_set_acq_status(OSC_ACQ_STATUS_READY);
    view_osc_toolbar_update();
}

static void quick_cursor_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    ui_channel_t ch = osc_data_get_selected_channel();
    if (ch >= UI_CH_COUNT) return;

    bool enabled = !osc_data_get_cursor_enabled(ch);
    osc_data_set_cursor_enabled(ch, enabled);
    view_osc_wave_display_set_cursor_visible(enabled);
    view_osc_toolbar_update();
}

static void quick_measure_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    ui_channel_t ch = osc_data_get_selected_channel();
    if (ch >= UI_CH_COUNT) ch = UI_CH_1;

    presenter_osc_channel_measure_dialog_open(ch);
}

static void update_quick_buttons(void)
{
    osc_state_t s;
    ui_backend_cmd_status_t cmd_status;
    bool single_pending = false;
    bool auto_pending = false;
    osc_data_snapshot(&s);

    if (s_auto_cmd_seq != 0U && ui_backend_cmd_status(s_auto_cmd_seq, &cmd_status)) {
        if (cmd_status.state == UI_BACKEND_CMD_PENDING) {
            auto_pending = true;
            lv_label_set_text(quick_status_label, "Auto busy");
            lv_obj_set_style_text_color(quick_status_label, lv_color_hex(0xD8C26A), 0);
        } else if (cmd_status.state == UI_BACKEND_CMD_ACKED) {
            lv_label_set_text(quick_status_label, "Scope ready");
            lv_obj_set_style_text_color(quick_status_label, lv_color_hex(0x8FCB8F), 0);
            s_auto_cmd_seq = 0U;
        } else if (cmd_status.state == UI_BACKEND_CMD_REJECTED ||
                   cmd_status.state == UI_BACKEND_CMD_TIMED_OUT) {
            lv_label_set_text(quick_status_label, "Auto failed");
            lv_obj_set_style_text_color(quick_status_label, lv_color_hex(0xE89A9A), 0);
            s_auto_cmd_seq = 0U;
        }
    } else if (s_single_cmd_seq != 0U && ui_backend_cmd_status(s_single_cmd_seq, &cmd_status)) {
        if (cmd_status.state == UI_BACKEND_CMD_PENDING) {
            single_pending = true;
            lv_label_set_text(quick_status_label, "Scope busy");
            lv_obj_set_style_text_color(quick_status_label, lv_color_hex(0xD8C26A), 0);
        } else if (cmd_status.state == UI_BACKEND_CMD_ACKED) {
            lv_label_set_text(quick_status_label, "Scope ready");
            lv_obj_set_style_text_color(quick_status_label, lv_color_hex(0x8FCB8F), 0);
            s_single_cmd_seq = 0U;
        } else if (cmd_status.state == UI_BACKEND_CMD_REJECTED ||
                   cmd_status.state == UI_BACKEND_CMD_TIMED_OUT) {
            lv_label_set_text(quick_status_label, "Scope failed");
            lv_obj_set_style_text_color(quick_status_label, lv_color_hex(0xE89A9A), 0);
        }
    } else {
        switch (s.acq_status) {
        case OSC_ACQ_STATUS_RUNNING:
            lv_label_set_text(quick_status_label, "Scope running");
            lv_obj_set_style_text_color(quick_status_label, lv_color_hex(0x8FCB8F), 0);
            break;
        case OSC_ACQ_STATUS_WAITING:
            lv_label_set_text(quick_status_label, "Waiting trig");
            lv_obj_set_style_text_color(quick_status_label, lv_color_hex(0xD8C26A), 0);
            break;
        case OSC_ACQ_STATUS_FAILED:
            lv_label_set_text(quick_status_label, "Scope failed");
            lv_obj_set_style_text_color(quick_status_label, lv_color_hex(0xE89A9A), 0);
            break;
        case OSC_ACQ_STATUS_READY:
        default:
            lv_label_set_text(quick_status_label, "Scope ready");
            lv_obj_set_style_text_color(quick_status_label, lv_color_hex(0x8C969D), 0);
            break;
        }
    }

    lv_label_set_text(quick_run_label, s.is_running ? "STOP" : "RUN");
    lv_obj_set_style_text_color(quick_run_label,
                                lv_color_hex(s.is_running ? UI_BTN_COLOR_STOP : UI_BTN_COLOR_RUN),
                                0);
    lv_obj_set_style_border_color(quick_btn_run,
                                  lv_color_hex(s.is_running ? UI_BTN_COLOR_STOP : UI_BTN_COLOR_RUN),
                                  0);

    lv_obj_set_style_border_color(quick_btn_auto,
                                  lv_color_hex(auto_pending ? 0xD8C26A :
                                               (s.trigger_mode == OSC_TRIGGER_MODE_AUTO ? UI_BTN_COLOR_WHITE : 0x4A4A58)),
                                  0);
    lv_obj_set_style_opa(quick_btn_auto, auto_pending ? LV_OPA_60 : LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(quick_btn_single,
                                  lv_color_hex(single_pending ? 0xD8C26A :
                                               (s.trigger_mode == OSC_TRIGGER_MODE_SINGLE ? UI_BTN_COLOR_WHITE : 0x4A4A58)),
                                  0);
    lv_obj_set_style_opa(quick_btn_single, single_pending ? LV_OPA_60 : LV_OPA_COVER, 0);

    bool cursor_enabled = s.selected_channel < UI_CH_COUNT &&
                          s.cursor_enabled[s.selected_channel];
    uint32_t cursor_color = s.selected_channel == UI_CH_2 ? UI_OSC_COLOR_CH2 : UI_OSC_COLOR_CH1;
    lv_obj_set_style_bg_color(quick_btn_cursor,
                              lv_color_hex(cursor_enabled ? 0x343440 : 0x25252D), 0);
    lv_obj_set_style_border_color(quick_btn_cursor,
                                  lv_color_hex(cursor_enabled ? cursor_color : 0x4A4A58), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(quick_btn_cursor, 0),
                                lv_color_hex(cursor_enabled ? cursor_color : 0xF0F0FA), 0);
}

static void view_osc_toolbar_set_cursor_visible(bool visible)
{
    view_osc_wave_display_set_cursor_visible(visible);
}

static void view_osc_toolbar_sync_cursor(void)
{
    ui_channel_t ch = osc_data_get_selected_channel();
    bool cursor_visible = model_osc_toolbar_get_visible() &&
                          ch < UI_CH_COUNT &&
                          osc_data_get_cursor_enabled(ch);
    view_osc_toolbar_set_cursor_visible(cursor_visible);
}

void view_osc_toolbar_init(lv_obj_t *screen)
{
    view_osc_toolbar = lv_obj_create(screen);
    lv_obj_set_size(view_osc_toolbar, OSC_SETTINGS_PANEL_W, OSC_SETTINGS_PANEL_H);
    lv_obj_set_pos(view_osc_toolbar, OSC_SETTINGS_PANEL_X, OSC_SETTINGS_PANEL_Y);
    lv_obj_set_style_bg_color(view_osc_toolbar, lv_color_hex(0x171720), 0);
    lv_obj_set_style_border_color(view_osc_toolbar, lv_color_hex(0x3A3A46), 0);
    lv_obj_set_style_border_width(view_osc_toolbar, 1, 0);
    lv_obj_set_style_radius(view_osc_toolbar, 4, 0);
    lv_obj_set_style_pad_all(view_osc_toolbar, 0, 0);
    lv_obj_remove_flag(view_osc_toolbar, LV_OBJ_FLAG_SCROLLABLE);

    s_normal_layer = lv_obj_create(view_osc_toolbar);
    lv_obj_set_size(s_normal_layer, 198, 416);
    lv_obj_set_pos(s_normal_layer, 0, 0);
    lv_obj_set_style_bg_opa(s_normal_layer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_normal_layer, 0, 0);
    lv_obj_set_style_pad_all(s_normal_layer, 0, 0);
    lv_obj_remove_flag(s_normal_layer, LV_OBJ_FLAG_SCROLLABLE);

    quick_btn_measure = create_quick_button(s_normal_layer, "Measure", 8, 8, 76, 26);
    quick_btn_cursor = create_quick_button(s_normal_layer, "Cursor", 90, 8, 76, 26);

    lv_obj_t *run_group = lv_obj_create(s_normal_layer);
    lv_obj_set_size(run_group, 184, 94);
    lv_obj_set_pos(run_group, 8, 42);
    lv_obj_set_style_bg_color(run_group, lv_color_hex(0x1D1D27), 0);
    lv_obj_set_style_border_width(run_group, 1, 0);
    lv_obj_set_style_border_color(run_group, lv_color_hex(0x3F3F4B), 0);
    lv_obj_set_style_radius(run_group, 5, 0);
    lv_obj_set_style_pad_all(run_group, 0, 0);
    lv_obj_remove_flag(run_group, LV_OBJ_FLAG_SCROLLABLE);

    quick_btn_single = create_quick_button(run_group, "SINGLE", 8, 10, 58, 26);
    quick_btn_auto = create_quick_button(run_group, "AUTO", 70, 6, 48, 34);
    quick_btn_run = create_quick_button(run_group, "RUN", 122, 10, 54, 26);
    quick_btn_default = create_quick_button(run_group, "DEFAULT", 26, 54, 74, 26);
    quick_btn_clear = create_quick_button(run_group, "CLEAR", 106, 54, 62, 26);
    quick_run_label = lv_obj_get_child(quick_btn_run, 0);
    quick_status_label = lv_label_create(run_group);
    lv_obj_set_pos(quick_status_label, 8, 80);
    lv_obj_set_width(quick_status_label, 168);
    lv_label_set_long_mode(quick_status_label, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(quick_status_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(quick_status_label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(quick_status_label, lv_color_hex(0x8C969D), 0);
    lv_label_set_text(quick_status_label, "Scope ready");

    osc_toolbar_trigger = view_create_osc_toolbar_trigger(s_normal_layer);
    osc_toolbar_vertical = view_create_osc_toolbar_vertical(s_normal_layer);
    osc_toolbar_horizontal = view_create_osc_toolbar_horizontal(s_normal_layer);
    osc_toolbar_cursors = view_create_osc_toolbar_cursors(s_normal_layer);

    lv_obj_set_pos(osc_toolbar_trigger, 4, 144);
    lv_obj_set_pos(osc_toolbar_vertical, 4, 234);
    lv_obj_set_pos(osc_toolbar_horizontal, 102, 234);
    lv_obj_set_pos(osc_toolbar_cursors, 4, 406);
    create_numeric_layer(view_osc_toolbar);

    update_quick_buttons();
    view_osc_toolbar_set_visible(model_osc_toolbar_get_visible());
}

void view_osc_toolbar_update(void)
{
    static bool     s_last_visible  = false;
    static uint32_t s_last_wave_v   = 0;
    static uint32_t s_last_sel_v    = 0;
    static uint32_t s_last_tool_v   = 0;
    static uint32_t s_last_cursor_v = 0;
    static bool     s_first_run     = true;

    bool visible = model_osc_toolbar_get_visible();
    uint32_t wave_v = osc_data_get_group_version(OSC_GROUP_WAVE_PARAM);
    uint32_t sel_v = osc_data_get_group_version(OSC_GROUP_SELECTION);
    uint32_t tool_v = osc_data_get_group_version(OSC_GROUP_TOOLBAR);
    uint32_t cursor_v = osc_data_get_group_version(OSC_GROUP_CURSOR);

    bool layout_changed = s_first_run || visible != s_last_visible;
    bool content_changed = s_first_run || wave_v != s_last_wave_v ||
                           sel_v != s_last_sel_v || tool_v != s_last_tool_v;
    bool cursor_changed = s_first_run || cursor_v != s_last_cursor_v;

    if (!layout_changed && !content_changed && !cursor_changed) return;

    s_first_run = false;
    s_last_visible = visible;
    s_last_wave_v = wave_v;
    s_last_sel_v = sel_v;
    s_last_tool_v = tool_v;
    s_last_cursor_v = cursor_v;

    if (layout_changed) {
        view_osc_toolbar_set_visible(visible);
    }
    if (visible && (layout_changed || content_changed || cursor_changed)) {
        view_osc_toolbar_switch_view(model_osc_toolbar_get_selected());
    }
}

void view_osc_toolbar_set_visible(bool visible)
{
    if (!view_osc_toolbar || !lv_obj_is_valid(view_osc_toolbar)) return;
    if (visible) {
        lv_obj_clear_flag(view_osc_toolbar, LV_OBJ_FLAG_HIDDEN);
    } else {
        if (presenter_osc_numeric_input_is_active()) presenter_osc_numeric_input_force_cancel();
        lv_obj_add_flag(view_osc_toolbar, LV_OBJ_FLAG_HIDDEN);
    }
    view_osc_toolbar_sync_cursor();
}

void view_osc_toolbar_switch_view(osc_toolbar_t option)
{
    (void)option;
    if (!osc_toolbar_vertical || !osc_toolbar_horizontal || !osc_toolbar_trigger || !osc_toolbar_cursors) return;
    if (!lv_obj_is_valid(osc_toolbar_vertical) || !lv_obj_is_valid(osc_toolbar_horizontal) ||
        !lv_obj_is_valid(osc_toolbar_trigger) || !lv_obj_is_valid(osc_toolbar_cursors)) return;
    lv_obj_remove_flag(osc_toolbar_vertical, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(osc_toolbar_horizontal, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(osc_toolbar_trigger, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_toolbar_cursors, LV_OBJ_FLAG_HIDDEN);

    update_quick_buttons();
    view_osc_toolbar_sync_cursor();
    view_osc_vertical_toolbar_update(osc_toolbar_vertical);
    view_osc_horizontal_toolbar_update(osc_toolbar_horizontal);
    view_osc_trigger_toolbar_update(osc_toolbar_trigger);
    view_osc_cursor_toolbar_update();
}

extern void model_osc_cursor_toolbar_update(void);

static void osc_toolbar_init_cb(lv_obj_t *screen)
{
    osc_data_init_once();
    model_osc_toolbar_init();
    view_osc_toolbar_init(screen);
}

static void osc_toolbar_update_cb(void)
{
    model_osc_cursor_toolbar_update();
    presenter_osc_numeric_input_update();
    if (quick_status_label) update_quick_buttons();
    view_osc_toolbar_update();
}

static void osc_toolbar_event_init_cb(void)
{
    g_osc_toolbar_event_init_count++;
    lv_obj_add_event_cb(quick_btn_single, quick_single_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(quick_btn_auto, quick_auto_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(quick_btn_run, quick_run_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(quick_btn_clear, quick_clear_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(quick_btn_default, quick_default_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(quick_btn_measure, quick_measure_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(quick_btn_cursor, quick_cursor_event_cb, LV_EVENT_CLICKED, NULL);
    event_init_osc_vertical_toolbar();
    event_init_osc_horizontal_toolbar();
    event_init_osc_trigger_toolbar();
    event_init_osc_cursor_toolbar_setting_btn();
    event_init_osc_numeric_input();
}

void view_osc_toolbar_numeric_open(osc_numeric_input_target_t target,
                                   ui_channel_t channel, bool time_units,
                                   const char *value, const char *unit)
{
    static const char *names[] = {"", "Voltage Offset", "Time Offset",
                                  "Trigger Level", "Voltage Scale", "Time Scale"};
    char title[40];
    if (target == OSC_NUMERIC_INPUT_TIME_OFFSET || target == OSC_NUMERIC_INPUT_TIME_SCALE)
        snprintf(title, sizeof(title), "%s", names[target]);
    else snprintf(title, sizeof(title), "CH%d  %s", (int)channel + 1, names[target]);
    lv_label_set_text(s_numeric_title, title);
    if (s_highlight_target)
        set_numeric_source_highlight(s_highlight_target, s_highlight_channel, false);
    s_highlight_target = target;
    s_highlight_channel = channel;
    set_numeric_source_highlight(target, channel, true);
    lv_dropdown_set_options(osc_numeric_unit_dropdown,
                            time_units ? "s\nms\nus\nns" : "V\nmV");
    uint16_t selected = 0;
    if (!strcmp(unit, "mV") || !strcmp(unit, "ms")) selected = 1;
    else if (!strcmp(unit, "us")) selected = 2;
    else if (!strcmp(unit, "ns")) selected = 3;
    lv_dropdown_set_selected(osc_numeric_unit_dropdown, selected);
    lv_obj_add_flag(s_normal_layer, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(s_numeric_layer, LV_OBJ_FLAG_HIDDEN);
    view_osc_toolbar_numeric_set_value(value, unit, "");
}

void view_osc_toolbar_numeric_set_value(const char *value, const char *unit,
                                        const char *status)
{
    char text[48];
    snprintf(text, sizeof(text), "%s %s", value ? value : "", unit ? unit : "");
    lv_label_set_text(s_numeric_value, text);
    lv_label_set_text(s_numeric_status, status ? status : "");
}

void view_osc_toolbar_numeric_close(void)
{
    if (!s_normal_layer || !s_numeric_layer) return;
    if (s_highlight_target) {
        set_numeric_source_highlight(s_highlight_target, s_highlight_channel, false);
        s_highlight_target = OSC_NUMERIC_INPUT_NONE;
    }
    lv_obj_add_flag(s_numeric_layer, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(s_normal_layer, LV_OBJ_FLAG_HIDDEN);
    view_osc_toolbar_switch_view(model_osc_toolbar_get_selected());
}

UI_MODULE_REGISTER(osc_toolbar) = {
    .name = "osc_toolbar",
    .init = osc_toolbar_init_cb,
    .update = osc_toolbar_update_cb,
    .event_init = osc_toolbar_event_init_cb,
    .update_period_ms = 33,
};
