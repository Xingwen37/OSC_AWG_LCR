#include "view_awg_bottom_bar.h"
#include "../common/ui_units.h"
#include "data/awg_data.h"
#include "core/ui_module.h"
#include "../models/model_awg_bottom_bar.h"
#include <stdio.h>

extern void event_init_awg_bottom_bar(void);

lv_obj_t *view_awg_bottom_bar[2];
static lv_obj_t *awg_title_labels[2];
static lv_obj_t *awg_wave_labels[2];
static lv_obj_t *awg_param_labels[2][AWG_PARAM_COUNT];

static void style_awg_tile(lv_obj_t *cont, uint32_t color_dim)
{
    lv_obj_set_style_bg_color(cont, lv_color_hex(UI_COLOR_BG_PANEL), LV_PART_MAIN);
    lv_obj_set_style_radius(cont, 5, LV_PART_MAIN);
    lv_obj_set_style_border_width(cont, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(cont, lv_color_hex(color_dim), LV_PART_MAIN);
    lv_obj_set_style_pad_all(cont, 5, LV_PART_MAIN);
    lv_obj_add_flag(cont, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
}

static lv_obj_t *create_awg_label(lv_obj_t *parent, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(label, &font_montserrat_14, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    return label;
}

lv_obj_t *view_awg_bottom_bar_create(lv_obj_t *parent,
                                     lv_obj_t *awg_param_labels[],
                                     uint32_t color,
                                     uint32_t color_dim,
                                     int32_t x,
                                     int32_t y)
{
    lv_obj_t *cont = lv_obj_create(parent);
    lv_obj_set_size(cont, 150, 52);
    lv_obj_set_pos(cont, x, y);
    style_awg_tile(cont, color_dim);

    int ch = x < 400 ? UI_CH_1 : UI_CH_2;

    lv_obj_t *accent = lv_obj_create(cont);
    lv_obj_set_size(accent, 4, 42);
    lv_obj_align(accent, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_color(accent, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_border_width(accent, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(accent, 2, LV_PART_MAIN);
    lv_obj_remove_flag(accent, LV_OBJ_FLAG_SCROLLABLE);

    awg_title_labels[ch] = create_awg_label(cont, color);
    lv_obj_set_pos(awg_title_labels[ch], 10, 1);
    lv_obj_set_width(awg_title_labels[ch], 84);
    lv_label_set_text(awg_title_labels[ch], ch == UI_CH_1 ? "AWG1" : "AWG2");

    awg_wave_labels[ch] = create_awg_label(cont, 0xF0F0FA);
    lv_obj_set_pos(awg_wave_labels[ch], 72, 1);
    lv_obj_set_width(awg_wave_labels[ch], 68);

    for (int i = 0; i < AWG_PARAM_COUNT; i++) {
        awg_param_labels[i] = create_awg_label(cont, color);
    }

    lv_obj_set_pos(awg_param_labels[AWG_PARAM_FREQ], 10, 25);
    lv_obj_set_width(awg_param_labels[AWG_PARAM_FREQ], 124);
    lv_obj_set_pos(awg_param_labels[AWG_PARAM_VPP], 10, 25);
    lv_obj_set_width(awg_param_labels[AWG_PARAM_VPP], 124);
    lv_obj_add_flag(awg_param_labels[AWG_PARAM_VPP], LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(awg_param_labels[AWG_PARAM_OFFSET], 10, 25);
    lv_obj_set_width(awg_param_labels[AWG_PARAM_OFFSET], 124);
    lv_obj_add_flag(awg_param_labels[AWG_PARAM_OFFSET], LV_OBJ_FLAG_HIDDEN);

    return cont;
}

void view_awg_bottom_bar_init(lv_obj_t *screen)
{
    view_awg_bottom_bar[0] = view_awg_bottom_bar_create(screen, awg_param_labels[0], UI_AWG_COLOR_CH1, UI_AWG_COLOR_CH1_DIM, 315, 423);
    view_awg_bottom_bar[1] = view_awg_bottom_bar_create(screen, awg_param_labels[1], UI_AWG_COLOR_CH2, UI_AWG_COLOR_CH2_DIM, 470, 423);
}

void view_awg_bottom_bar_update(void)
{
    static uint32_t s_last_version = 0;
    uint32_t v = awg_data_get_version();
    if (v == s_last_version) return;
    s_last_version = v;

    awg_state_t s;
    awg_data_snapshot(&s);

    for (int ch = 0; ch < UI_CH_COUNT; ch++) {
        const uint32_t color = ch == UI_CH_1 ? UI_AWG_COLOR_CH1 : UI_AWG_COLOR_CH2;
        const uint32_t color_dim = ch == UI_CH_1 ? UI_AWG_COLOR_CH1_DIM : UI_AWG_COLOR_CH2_DIM;
        const awg_wave_type_t wave = s.wave_type[ch];
        const char *wave_name = wave < AWG_WAVE_COUNT ? AWG_WAVE_META[wave].name : "Off";
        char text[48];

        lv_obj_set_style_border_color(view_awg_bottom_bar[ch],
                                      lv_color_hex(s.ch_enabled[ch] ? color : color_dim),
                                      0);
        lv_obj_set_style_text_color(awg_title_labels[ch],
                                    lv_color_hex(s.ch_enabled[ch] ? color : color_dim),
                                    0);
        lv_label_set_text(awg_wave_labels[ch], wave_name);

        snprintf(text, sizeof(text), "%.3fHz", s.data[ch][AWG_PARAM_FREQ]);
        lv_label_set_text(awg_param_labels[ch][AWG_PARAM_FREQ], text);
        snprintf(text, sizeof(text), "%.3fVpp", s.data[ch][AWG_PARAM_VPP]);
        lv_label_set_text(awg_param_labels[ch][AWG_PARAM_VPP], text);
        snprintf(text, sizeof(text), "Off %.3fV", s.data[ch][AWG_PARAM_OFFSET]);
        lv_label_set_text(awg_param_labels[ch][AWG_PARAM_OFFSET], text);
    }

    ui_channel_t selected = awg_data_get_selected_channel();
    if (selected < UI_CH_COUNT) {
        uint32_t selected_color = selected == UI_CH_1 ? UI_AWG_COLOR_CH1 : UI_AWG_COLOR_CH2;
        lv_obj_set_style_border_color(view_awg_bottom_bar[selected], lv_color_hex(selected_color), 0);
    }
}

static void awg_bottom_bar_init_cb(lv_obj_t *screen)
{
    awg_data_init_once();
    model_awg_bottom_bar_init();
    view_awg_bottom_bar_init(screen);
    model_awg_bottom_bar_update();
    view_awg_bottom_bar_update();
}

static void awg_bottom_bar_update_cb(void)
{
    view_awg_bottom_bar_update();
}

UI_MODULE_REGISTER(awg_bottom_bar) = {
    .name = "awg_bottom_bar",
    .init = awg_bottom_bar_init_cb,
    .update = awg_bottom_bar_update_cb,
    .event_init = event_init_awg_bottom_bar,
    .update_period_ms = 100,
};
