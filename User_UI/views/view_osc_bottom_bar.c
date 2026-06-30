#include "view_osc_bottom_bar.h"
#include "common/ui_osc_meta.h"
#include "core/ui_module.h"
#include "data/osc_data.h"
#include "models/model_osc_bottom_bar.h"
#include <stdio.h>

extern void event_init_osc_bottom_bar(void);

lv_obj_t *view_osc_bottom_bar[UI_CH_COUNT];
lv_obj_t *osc_meas_cont[UI_CH_COUNT];
lv_obj_t *osc_ch_enable_btn[UI_CH_COUNT];

static lv_obj_t *meas_labels[UI_CH_COUNT][OSC_MEAS_BTN_COUNT];
static lv_obj_t *osc_ch_title_label[UI_CH_COUNT];
static lv_obj_t *osc_ch_scale_label[UI_CH_COUNT];
static lv_obj_t *osc_ch_status_label[UI_CH_COUNT];

static const char *osc_coupling_text(osc_coupling_t coupling)
{
    switch (coupling) {
    case OSC_COUPLING_AC:  return "AC";
    case OSC_COUPLING_GND: return "GND";
    case OSC_COUPLING_DC:
    default:               return "DC";
    }
}

static void format_volts(char *buf, size_t len, float value, const char *suffix)
{
    float abs_v = value < 0.0f ? -value : value;
    const char *sign = value < 0.0f ? "-" : "";

    if (abs_v < 1.0f) {
        snprintf(buf, len, "%s%.0fmV%s", sign, abs_v * 1000.0f, suffix);
    } else if (abs_v < 10.0f) {
        snprintf(buf, len, "%s%.2fV%s", sign, abs_v, suffix);
    } else {
        snprintf(buf, len, "%s%.0fV%s", sign, abs_v, suffix);
    }
}

static void style_channel_tile(lv_obj_t *cont, uint32_t color_dim)
{
    lv_obj_set_style_bg_color(cont, lv_color_hex(UI_COLOR_BG_PANEL), LV_PART_MAIN);
    lv_obj_set_style_radius(cont, 5, LV_PART_MAIN);
    lv_obj_set_style_border_width(cont, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(cont, lv_color_hex(color_dim), LV_PART_MAIN);
    lv_obj_set_style_pad_all(cont, 6, LV_PART_MAIN);
    lv_obj_add_flag(cont, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
}

static lv_obj_t *create_label(lv_obj_t *parent, uint32_t color, const char *text, int32_t x, int32_t y, int32_t w)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_width(label, w);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(label, &font_montserrat_14, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    lv_label_set_text(label, text);
    lv_obj_add_flag(label, LV_OBJ_FLAG_EVENT_BUBBLE);
    return label;
}

lv_obj_t *view_create_bottom_measure_bar(lv_obj_t *parent,
                                         ui_channel_t channel_index,
                                         const char *ch_name,
                                         lv_obj_t *meas_labels[],
                                         uint32_t color,
                                         uint32_t color_dim,
                                         int32_t x,
                                         int32_t y)
{
    lv_obj_t *cont = lv_obj_create(parent);
    lv_obj_set_size(cont, 150, 52);
    lv_obj_set_pos(cont, x, y);
    style_channel_tile(cont, color_dim);

    view_osc_bottom_bar[channel_index] = cont;
    osc_meas_cont[channel_index] = cont;
    osc_ch_enable_btn[channel_index] = cont;

    lv_obj_t *accent = lv_obj_create(cont);
    lv_obj_set_size(accent, 4, 42);
    lv_obj_align(accent, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_color(accent, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_border_width(accent, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(accent, 2, LV_PART_MAIN);
    lv_obj_add_flag(accent, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_remove_flag(accent, LV_OBJ_FLAG_SCROLLABLE);

    osc_ch_title_label[channel_index] = create_label(cont, color, ch_name, 10, 1, 48);
    osc_ch_scale_label[channel_index] = create_label(cont, 0xF0F0FA, "", 58, 1, 78);
    osc_ch_status_label[channel_index] = create_label(cont, color, "", 10, 25, 126);

    for (int i = 0; i < OSC_MEAS_BTN_COUNT; i++) {
        meas_labels[i] = lv_label_create(cont);
        lv_obj_set_style_text_color(meas_labels[i], lv_color_hex(color), 0);
        lv_obj_add_flag(meas_labels[i], LV_OBJ_FLAG_HIDDEN);
    }

    return cont;
}

void view_osc_bottom_bar_init(lv_obj_t *screen)
{
    view_osc_bottom_bar[UI_CH_1] = view_create_bottom_measure_bar(screen, UI_CH_1, "CH1", meas_labels[UI_CH_1], UI_OSC_COLOR_CH1, UI_OSC_COLOR_CH1_DIM, 5, 423);
    view_osc_bottom_bar[UI_CH_2] = view_create_bottom_measure_bar(screen, UI_CH_2, "CH2", meas_labels[UI_CH_2], UI_OSC_COLOR_CH2, UI_OSC_COLOR_CH2_DIM, 160, 423);
}

void view_osc_bottom_bar_update(void)
{
    static uint32_t s_last_meas_v = 0;
    static uint32_t s_last_sel_v  = 0;
    static uint32_t s_last_wave_v = 0;
    static uint32_t s_last_tool_v = 0;
    uint32_t v_meas = osc_data_get_group_version(OSC_GROUP_MEAS);
    uint32_t v_sel  = osc_data_get_group_version(OSC_GROUP_SELECTION);
    uint32_t v_wave = osc_data_get_group_version(OSC_GROUP_WAVE_PARAM);
    uint32_t v_tool = osc_data_get_group_version(OSC_GROUP_TOOLBAR);
    if (v_meas == s_last_meas_v && v_sel == s_last_sel_v && v_wave == s_last_wave_v && v_tool == s_last_tool_v) return;
    s_last_meas_v = v_meas;
    s_last_sel_v  = v_sel;
    s_last_wave_v = v_wave;
    s_last_tool_v = v_tool;

    osc_state_t s;
    osc_data_snapshot(&s);

    ui_channel_t selected_channel = osc_data_get_selected_channel();
    for (int ch = 0; ch < UI_CH_COUNT; ch++) {
        uint32_t color = ch == UI_CH_1 ? UI_OSC_COLOR_CH1 : UI_OSC_COLOR_CH2;
        uint32_t color_dim = ch == UI_CH_1 ? UI_OSC_COLOR_CH1_DIM : UI_OSC_COLOR_CH2_DIM;
        bool selected = selected_channel == ch;
        char text[32];

        format_volts(text, sizeof(text), s.voltage_scale[ch], "/div");
        lv_label_set_text(osc_ch_scale_label[ch], text);

        snprintf(text, sizeof(text), "%s  %s", osc_coupling_text(s.coupling[ch]), s.ch_enabled[ch] ? "ON" : "OFF");
        lv_label_set_text(osc_ch_status_label[ch], text);

        lv_obj_set_style_border_color(view_osc_bottom_bar[ch], lv_color_hex(selected ? color : color_dim), 0);
        lv_obj_set_style_text_color(osc_ch_title_label[ch], lv_color_hex(s.ch_enabled[ch] ? color : color_dim), 0);
        lv_obj_set_style_text_color(osc_ch_scale_label[ch], lv_color_hex(s.ch_enabled[ch] ? color : color_dim), 0);
    }
}

static void osc_bottom_bar_init_cb(lv_obj_t *screen)
{
    osc_data_init_once();
    model_osc_bottom_bar_init();
    view_osc_bottom_bar_init(screen);
    view_osc_bottom_bar_update();
}

static void osc_bottom_bar_update_cb(void)
{
    model_osc_bottom_bar_update();
    view_osc_bottom_bar_update();
}

UI_MODULE_REGISTER(osc_bottom_bar) = {
    .name = "osc_bottom_bar",
    .init = osc_bottom_bar_init_cb,
    .update = osc_bottom_bar_update_cb,
    .event_init = event_init_osc_bottom_bar,
    .update_period_ms = 100,
};
