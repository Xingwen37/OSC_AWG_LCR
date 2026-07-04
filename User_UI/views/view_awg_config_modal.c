#include "view_awg_config_modal.h"

#include "core/ui_module.h"
#include "data/awg_data.h"
#include "models/model_awg_config_modal.h"
#include "presenters/presenter_awg_config_modal.h"
#include "presenters/presenter_awg_toolbar.h"
#include <stdio.h>
#include <string.h>

#define MODAL_W 574
#define MODAL_H 350
#define PANEL_W 276
#define PANEL_H 326
#define PREVIEW_POINT_COUNT 33

lv_obj_t *view_awg_config_modal;
lv_obj_t *awg_config_modal_btn_close;
lv_obj_t *awg_config_modal_panels[UI_CH_COUNT];
lv_obj_t *awg_config_modal_output_btns[UI_CH_COUNT];
lv_obj_t *awg_config_modal_wave_btns[UI_CH_COUNT];
lv_obj_t *awg_config_modal_freq_values[UI_CH_COUNT];
lv_obj_t *awg_config_modal_vpp_values[UI_CH_COUNT];
lv_obj_t *awg_config_modal_offset_values[UI_CH_COUNT];
lv_obj_t *awg_config_modal_phase_values[UI_CH_COUNT];
lv_obj_t *awg_config_modal_freq_mode_btns[UI_CH_COUNT][2];
lv_obj_t *awg_config_modal_level_mode_btns[UI_CH_COUNT][4];
volatile uint32_t g_awg_config_modal_update_count;
volatile uint32_t g_awg_config_modal_updates_per_s;

static lv_obj_t *s_modal;
static lv_obj_t *s_mode_btns[UI_CH_COUNT];
static lv_obj_t *s_channel_labels[UI_CH_COUNT];
static lv_obj_t *s_preview_lines[UI_CH_COUNT];
static lv_obj_t *s_freq_unit_labels[UI_CH_COUNT];
static lv_obj_t *s_vpp_unit_labels[UI_CH_COUNT];
static lv_obj_t *s_offset_unit_labels[UI_CH_COUNT];
static lv_obj_t *s_level_note_labels[UI_CH_COUNT];
static lv_point_precise_t s_preview_points[UI_CH_COUNT][PREVIEW_POINT_COUNT];
static bool s_edit_active;
static ui_channel_t s_edit_channel = UI_CH_1;
static int s_edit_target = AWG_NUMERIC_INPUT_NONE;
static char s_edit_value[24];
static char s_edit_unit[8];
static bool s_unit_pinned[UI_CH_COUNT][AWG_NUMERIC_INPUT_PHASE + 1];
static char s_display_unit[UI_CH_COUNT][AWG_NUMERIC_INPUT_PHASE + 1][8];
static float s_display_multiplier[UI_CH_COUNT][AWG_NUMERIC_INPUT_PHASE + 1];
static bool s_period_mode[UI_CH_COUNT];
static bool s_high_low_mode[UI_CH_COUNT];

static void perf_note_awg_config_update(void)
{
    static uint32_t s_window_start_ms;
    static uint32_t s_window_updates;

    uint32_t now = lv_tick_get();
    if (s_window_start_ms == 0U) s_window_start_ms = now;
    s_window_updates++;
    g_awg_config_modal_update_count++;

    uint32_t elapsed = now - s_window_start_ms;
    if (elapsed >= 1000U) {
        g_awg_config_modal_updates_per_s = (s_window_updates * 1000U) / elapsed;
        s_window_start_ms = now;
        s_window_updates = 0U;
    }
}

static uint32_t channel_color(ui_channel_t channel)
{
    return channel == UI_CH_2 ? UI_AWG_COLOR_CH2 : UI_AWG_COLOR_CH1;
}

static uint32_t channel_dim_color(ui_channel_t channel)
{
    return channel == UI_CH_2 ? UI_AWG_COLOR_CH2_DIM : UI_AWG_COLOR_CH1_DIM;
}

static lv_obj_t *create_label(lv_obj_t *parent, const char *text, int32_t x, int32_t y,
                              uint32_t color, const lv_font_t *font)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(label, font, 0);
    return label;
}

static lv_obj_t *create_button(lv_obj_t *parent, const char *text,
                               int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_pos(button, x, y);
    lv_obj_set_size(button, w, h);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x171A1F), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(button, 1, 0);
    lv_obj_set_style_border_color(button, lv_color_hex(0x53616A), 0);
    lv_obj_set_style_radius(button, 3, 0);
    lv_obj_set_style_shadow_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(button, 0, 0);
    lv_obj_remove_flag(button, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(label, w - 4);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xE6EBED), 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
    lv_obj_center(label);
    return button;
}

static void style_dropdown_list(lv_obj_t *dropdown);
static void build_wave_options(char *buffer, size_t length)
{
    buffer[0] = '\0';
    for (int i = 0; i < AWG_WAVE_COUNT; i++) {
        size_t used = strlen(buffer);
        snprintf(buffer + used, length - used, "%s%s",
                 i == 0 ? "" : "\n", AWG_WAVE_META[i].name);
    }
}

static void dropdown_open_event_cb(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_CLICKED || code == LV_EVENT_VALUE_CHANGED) {
        style_dropdown_list(lv_event_get_target(event));
    }
}

static lv_obj_t *create_dropdown(lv_obj_t *parent, const char *options,
                                 int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *dropdown = lv_dropdown_create(parent);
    lv_obj_set_pos(dropdown, x, y);
    lv_obj_set_size(dropdown, w, h);
    lv_dropdown_set_options(dropdown, options);
    lv_obj_set_style_bg_color(dropdown, lv_color_hex(0x1B2429), 0);
    lv_obj_set_style_bg_opa(dropdown, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(dropdown, 1, 0);
    lv_obj_set_style_border_color(dropdown, lv_color_hex(0x53616A), 0);
    lv_obj_set_style_radius(dropdown, 3, 0);
    lv_obj_set_style_pad_top(dropdown, 5, 0);
    lv_obj_set_style_pad_bottom(dropdown, 0, 0);
    lv_obj_set_style_pad_left(dropdown, 4, 0);
    lv_obj_set_style_pad_right(dropdown, 12, 0);
    lv_obj_set_style_text_color(dropdown, lv_color_hex(0xE6EBED), 0);
    lv_obj_set_style_text_font(dropdown, &lv_font_montserrat_16, 0);
    lv_obj_set_style_shadow_opa(dropdown, LV_OPA_TRANSP, 0);
    lv_dropdown_set_symbol(dropdown, LV_SYMBOL_DOWN);
    lv_obj_set_style_bg_color(dropdown, lv_color_hex(0x222A31), LV_PART_INDICATOR);
    lv_obj_set_style_text_color(dropdown, lv_color_hex(0xD8DEE2), LV_PART_INDICATOR);
    lv_obj_set_style_text_font(dropdown, &lv_font_montserrat_16, LV_PART_INDICATOR);
    lv_obj_remove_flag(dropdown, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(dropdown, dropdown_open_event_cb, LV_EVENT_ALL, NULL);
    return dropdown;
}

static void style_dropdown_list(lv_obj_t *dropdown)
{
    lv_obj_t *list = lv_dropdown_get_list(dropdown);
    if (!list) return;

    lv_obj_set_height(list, 126);
    lv_obj_set_style_bg_color(list, lv_color_hex(0x171A1F), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(list, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(list, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(list, lv_color_hex(0x53616A), LV_PART_MAIN);
    lv_obj_set_style_radius(list, 4, LV_PART_MAIN);
    lv_obj_set_style_shadow_opa(list, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_pad_all(list, 3, LV_PART_MAIN);
    lv_obj_set_style_pad_row(list, 3, LV_PART_MAIN);
    lv_obj_set_style_text_color(list, lv_color_hex(0xF0F2F4), LV_PART_MAIN);
    lv_obj_set_style_text_font(list, &lv_font_montserrat_16, LV_PART_MAIN);
    lv_obj_set_style_bg_color(list, lv_color_hex(0x222A31),
                              LV_PART_SELECTED | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(list, lv_obj_get_style_text_color(dropdown, 0),
                                LV_PART_SELECTED | LV_STATE_CHECKED);
}

static lv_obj_t *create_readout(lv_obj_t *parent, const char *title,
                                const char *secondary,
                                int32_t x, int32_t y, int32_t w, int32_t h,
                                uint32_t color, bool large, lv_obj_t **unit_label,
                                lv_obj_t **primary_btn, lv_obj_t **secondary_btn)
{
    lv_obj_t *frame = lv_obj_create(parent);
    lv_obj_set_pos(frame, x, y);
    lv_obj_set_size(frame, w, h);
    lv_obj_set_style_bg_color(frame, lv_color_black(), 0);
    lv_obj_set_style_border_width(frame, 1, 0);
    lv_obj_set_style_border_color(frame, lv_color_hex(0x566269), 0);
    lv_obj_set_style_radius(frame, 2, 0);
    lv_obj_set_style_pad_all(frame, 0, 0);
    lv_obj_remove_flag(frame, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    int32_t label_width = large ? 47 : 43;
    lv_obj_t *label_block = lv_obj_create(frame);
    lv_obj_set_pos(label_block, 3, 3);
    lv_obj_set_size(label_block, label_width, h - 6);
    lv_obj_set_style_bg_color(label_block, lv_color_black(), 0);
    lv_obj_set_style_border_width(label_block, 1, 0);
    lv_obj_set_style_border_color(label_block, lv_color_hex(0x59656A), 0);
    lv_obj_set_style_radius(label_block, 1, 0);
    lv_obj_set_style_pad_all(label_block, 0, 0);
    lv_obj_remove_flag(label_block, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *badge = lv_obj_create(label_block);
    lv_obj_set_pos(badge, 3, 3);
    lv_obj_set_size(badge, label_width - 5, 19);
    lv_obj_set_style_bg_color(badge, lv_color_hex(color), 0);
    lv_obj_set_style_border_width(badge, 0, 0);
    lv_obj_set_style_radius(badge, 1, 0);
    lv_obj_set_style_pad_all(badge, 0, 0);
    lv_obj_remove_flag(badge, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(badge, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *badge_label = create_label(badge, title, 1, 2, 0x07090A,
                                         &lv_font_montserrat_12);
    lv_obj_set_width(badge_label, label_width - 7);
    lv_obj_set_style_text_align(badge_label, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t *secondary_block = lv_obj_create(label_block);
    lv_obj_set_pos(secondary_block, 3, h - 35);
    lv_obj_set_size(secondary_block, label_width - 5, 19);
    lv_obj_set_style_bg_color(secondary_block, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(secondary_block, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(secondary_block, 0, 0);
    lv_obj_set_style_radius(secondary_block, 1, 0);
    lv_obj_set_style_pad_all(secondary_block, 0, 0);
    lv_obj_remove_flag(secondary_block, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(secondary_block, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *secondary_label = create_label(secondary_block, secondary, 1, 2,
                                             0xAAB2B6, &lv_font_montserrat_12);
    lv_obj_set_width(secondary_label, label_width - 7);
    lv_obj_set_style_text_align(secondary_label, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t *accent = lv_obj_create(label_block);
    lv_obj_set_pos(accent, label_width - 8, h - 13);
    lv_obj_set_size(accent, 5, 5);
    lv_obj_set_style_bg_color(accent, lv_color_hex(color), 0);
    lv_obj_set_style_border_width(accent, 0, 0);
    lv_obj_set_style_radius(accent, 0, 0);
    lv_obj_set_style_pad_all(accent, 0, 0);
    lv_obj_remove_flag(accent, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *value = create_button(frame, "", label_width + 6, 3,
                                    w - label_width - 9, h - 6);
    lv_obj_set_style_bg_color(value, lv_color_black(), 0);
    lv_obj_set_style_border_width(value, 1, 0);
    lv_obj_set_style_border_color(value, lv_color_hex(0x59656A), 0);
    lv_obj_set_style_text_font(lv_obj_get_child(value, 0),
                               large ? &lv_font_montserrat_28 : &lv_font_montserrat_20, 0);

    *unit_label = create_label(value, "", 0, 2, 0xD3D8DA, &lv_font_montserrat_12);
    lv_obj_set_width(*unit_label, w - label_width - 15);
    lv_obj_set_style_text_align(*unit_label, LV_TEXT_ALIGN_RIGHT, 0);
    if (primary_btn) *primary_btn = badge;
    if (secondary_btn) *secondary_btn = secondary_block;
    return value;
}

static void update_preview(ui_channel_t channel, awg_wave_type_t wave)
{
    static const int8_t sine_y[PREVIEW_POINT_COUNT] = {
        22, 19, 17, 14, 12, 10, 9, 8, 9, 10, 12, 14, 17, 19, 22, 25, 27,
        30, 32, 34, 35, 36, 35, 34, 32, 30, 27, 25, 22, 19, 17, 14, 12
    };

    for (int i = 0; i < PREVIEW_POINT_COUNT; i++) {
        int32_t y = 22;
        switch (wave) {
        case AWG_WAVE_SINE: y = sine_y[i]; break;
        case AWG_WAVE_SQUARE: y = i < 16 ? 8 : 36; break;
        case AWG_WAVE_TRIANGLE: y = i < 16 ? 36 - (i * 28 / 16) : 8 + ((i - 16) * 28 / 16); break;
        case AWG_WAVE_PULSE: y = (i >= 12 && i <= 19) ? 8 : 36; break;
        case AWG_WAVE_NOISE: y = 10 + ((i * 17 + 5) % 25); break;
        default: y = 22; break;
        }
        s_preview_points[channel][i].x = i * 2;
        s_preview_points[channel][i].y = y;
    }
    lv_line_set_points(s_preview_lines[channel], s_preview_points[channel], PREVIEW_POINT_COUNT);
}

static void create_preview(lv_obj_t *panel, ui_channel_t channel)
{
    uint32_t color = channel_color(channel);
    lv_obj_t *frame = lv_obj_create(panel);
    lv_obj_set_pos(frame, 184, 266);
    lv_obj_set_size(frame, 76, 46);
    lv_obj_set_style_bg_color(frame, lv_color_hex(0x151A1D), 0);
    lv_obj_set_style_border_width(frame, 1, 0);
    lv_obj_set_style_border_color(frame, lv_color_hex(0x59666B), 0);
    lv_obj_set_style_radius(frame, 1, 0);
    lv_obj_set_style_pad_all(frame, 5, 0);
    lv_obj_remove_flag(frame, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    for (int i = 0; i < 3; i++) {
        lv_obj_t *grid = lv_obj_create(frame);
        lv_obj_set_pos(grid, 0, 8 + i * 14);
        lv_obj_set_size(grid, 66, 1);
        lv_obj_set_style_bg_color(grid, lv_color_hex(0x3B464B), 0);
        lv_obj_set_style_border_width(grid, 0, 0);
        lv_obj_set_style_radius(grid, 0, 0);
        lv_obj_set_style_pad_all(grid, 0, 0);
        lv_obj_remove_flag(grid, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    }

    s_preview_lines[channel] = lv_line_create(frame);
    lv_obj_set_style_line_color(s_preview_lines[channel], lv_color_hex(color), 0);
    lv_obj_set_style_line_width(s_preview_lines[channel], 2, 0);
    lv_obj_remove_flag(s_preview_lines[channel], LV_OBJ_FLAG_CLICKABLE);
}

static void create_channel_panel(lv_obj_t *parent, ui_channel_t channel, int32_t x)
{
    uint32_t color = channel_color(channel);
    lv_obj_t *panel = lv_obj_create(parent);
    awg_config_modal_panels[channel] = panel;
    lv_obj_set_pos(panel, x, 14);
    lv_obj_set_size(panel, PANEL_W, PANEL_H);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x181D20), 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_border_color(panel, lv_color_hex(channel_dim_color(channel)), 0);
    lv_obj_set_style_radius(panel, 2, 0);
    lv_obj_set_style_pad_all(panel, 0, 0);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *top_band = lv_obj_create(panel);
    lv_obj_set_pos(top_band, 0, 0);
    lv_obj_set_size(top_band, PANEL_W, 43);
    lv_obj_set_style_bg_color(top_band, lv_color_hex(0x050607), 0);
    lv_obj_set_style_border_width(top_band, 0, 0);
    lv_obj_set_style_radius(top_band, 0, 0);
    lv_obj_set_style_pad_all(top_band, 0, 0);
    lv_obj_remove_flag(top_band, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *gutter = lv_obj_create(panel);
    lv_obj_set_pos(gutter, 0, 43);
    lv_obj_set_size(gutter, 27, PANEL_H - 43);
    lv_obj_set_style_bg_color(gutter, lv_color_hex(0x050607), 0);
    lv_obj_set_style_border_width(gutter, 0, 0);
    lv_obj_set_style_radius(gutter, 0, 0);
    lv_obj_set_style_pad_all(gutter, 0, 0);
    lv_obj_remove_flag(gutter, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    char wave_options[64];
    build_wave_options(wave_options, sizeof(wave_options));
    awg_config_modal_wave_btns[channel] =
        create_dropdown(panel, wave_options, 33, 6, 104, 32);
    s_mode_btns[channel] = create_button(panel, "|||  Continuous  v", 143, 6, 117, 32);
    lv_obj_set_style_text_font(lv_obj_get_child(s_mode_btns[channel], 0),
                               &font_montserrat_14, 0);
    lv_obj_set_style_border_color(s_mode_btns[channel], lv_color_hex(color), 0);
    lv_obj_set_style_bg_color(s_mode_btns[channel], lv_color_hex(0x1B2429), 0);

    awg_config_modal_freq_values[channel] = create_readout(panel, "FREQ", "Period",
                                                            28, 47, 232, 72, color, true,
                                                            &s_freq_unit_labels[channel],
                                                            &awg_config_modal_freq_mode_btns[channel][0],
                                                            &awg_config_modal_freq_mode_btns[channel][1]);
    awg_config_modal_vpp_values[channel] = create_readout(panel, "AMP", "High",
                                                           28, 125, 113, 64, color, false,
                                                           &s_vpp_unit_labels[channel],
                                                           &awg_config_modal_level_mode_btns[channel][0],
                                                           &awg_config_modal_level_mode_btns[channel][2]);
    awg_config_modal_offset_values[channel] = create_readout(panel, "OFFS", "Low",
                                                              147, 125, 113, 64, color, false,
                                                              &s_offset_unit_labels[channel],
                                                              &awg_config_modal_level_mode_btns[channel][1],
                                                              &awg_config_modal_level_mode_btns[channel][3]);
    s_level_note_labels[channel] = create_label(panel, "Level UI only", 74, 188,
                                                0x879198, &lv_font_montserrat_12);
    lv_obj_set_width(s_level_note_labels[channel], 160);
    lv_obj_set_style_text_align(s_level_note_labels[channel], LV_TEXT_ALIGN_CENTER, 0);

    create_label(panel, "Phase", 46, 202, 0xD4DADD, &font_montserrat_14);
    awg_config_modal_phase_values[channel] = create_button(panel, "0.00 deg", 91, 197, 91, 30);
    lv_obj_set_style_bg_color(awg_config_modal_phase_values[channel], lv_color_black(), 0);
    lv_obj_set_style_border_color(awg_config_modal_phase_values[channel], lv_color_hex(0x39444A), 0);

    char channel_text[4];
    snprintf(channel_text, sizeof(channel_text), "%d", (int)channel + 1);
    s_channel_labels[channel] = create_label(panel, channel_text, 4, 139, color,
                                              &lv_font_montserrat_28);
    awg_config_modal_output_btns[channel] = create_button(panel, "ON", 1, 176, 25, 34);
    lv_obj_set_style_border_width(awg_config_modal_output_btns[channel], 0, 0);
    lv_obj_set_style_bg_opa(awg_config_modal_output_btns[channel], LV_OPA_TRANSP, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(awg_config_modal_output_btns[channel], 0),
                                lv_color_hex(color), 0);

    create_preview(panel, channel);
}

static const char *frequency_unit(float value)
{
    return value >= 1000000.0f ? "MHz" : (value >= 1000.0f ? "kHz" : "Hz");
}

static float frequency_multiplier(float value)
{
    return value >= 1000000.0f ? 1000000.0f : (value >= 1000.0f ? 1000.0f : 1.0f);
}

static const char *time_unit(float value)
{
    if (value <= 0.0f) return "s";
    if (value < 0.000001f) return "ns";
    if (value < 0.001f) return "us";
    if (value < 1.0f) return "ms";
    return "s";
}

static float time_multiplier(float value)
{
    if (value <= 0.0f) return 1.0f;
    if (value < 0.000001f) return 0.000000001f;
    if (value < 0.001f) return 0.000001f;
    if (value < 1.0f) return 0.001f;
    return 1.0f;
}

static void format_fixed_significant(char *buffer, size_t length,
                                     float value, int significant_digits)
{
    float magnitude = value < 0.0f ? -value : value;
    int integer_digits = 1;

    if (magnitude >= 1.0f) {
        float scaled = magnitude;
        integer_digits = 0;
        while (scaled >= 1.0f) {
            integer_digits++;
            scaled /= 10.0f;
        }
    }

    int decimals = significant_digits - integer_digits;
    if (decimals < 0) decimals = 0;
    snprintf(buffer, length, "%.*f", decimals, value);
}

static bool get_pinned_unit(ui_channel_t channel, int target,
                            const char **unit, float *multiplier)
{
    if (channel >= UI_CH_COUNT ||
        target <= AWG_NUMERIC_INPUT_NONE ||
        target > AWG_NUMERIC_INPUT_PHASE ||
        !s_unit_pinned[channel][target]) {
        return false;
    }
    *unit = s_display_unit[channel][target];
    *multiplier = s_display_multiplier[channel][target] != 0.0f
                      ? s_display_multiplier[channel][target]
                      : 1.0f;
    return true;
}

static bool is_editing(ui_channel_t channel, int target)
{
    return s_edit_active && s_edit_channel == channel && s_edit_target == target;
}

static void style_value_state(lv_obj_t *value, bool editing, uint32_t color)
{
    (void)editing;
    (void)color;
    lv_obj_set_style_border_width(value, 1, 0);
    lv_obj_set_style_border_color(value, lv_color_hex(0x59656A), 0);
    lv_obj_set_style_bg_color(value, lv_color_black(), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(value, 0),
                                lv_color_hex(0xE6EBED), 0);
}

static void style_mode_button(lv_obj_t *button, bool active, uint32_t color)
{
    if (!button) return;
    lv_obj_set_style_bg_color(button, lv_color_hex(active ? color : 0x000000), 0);
    lv_obj_set_style_bg_opa(button, active ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_text_color(button,
                                lv_color_hex(active ? 0x07090A : 0xAAB2B6), 0);
    if (lv_obj_get_child_cnt(button) > 0) {
        lv_obj_set_style_text_color(lv_obj_get_child(button, 0),
                                    lv_color_hex(active ? 0x07090A : 0xAAB2B6), 0);
    }
}

static const char *cursor_text(void)
{
    return ((lv_tick_get() / 500U) % 2U) == 0U ? "|" : "";
}

static void format_edit_text(char *buffer, size_t length)
{
    snprintf(buffer, length, "%s%s", s_edit_value, cursor_text());
}

void view_awg_config_modal_init(lv_obj_t *screen)
{
    view_awg_config_modal = lv_obj_create(screen);
    lv_obj_set_pos(view_awg_config_modal, 10, 8);
    lv_obj_set_size(view_awg_config_modal, MODAL_W, MODAL_H);
    lv_obj_set_style_bg_color(view_awg_config_modal, lv_color_hex(0x050607), 0);
    lv_obj_set_style_bg_opa(view_awg_config_modal, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(view_awg_config_modal, 0, 0);
    lv_obj_set_style_radius(view_awg_config_modal, 0, 0);
    lv_obj_set_style_pad_all(view_awg_config_modal, 0, 0);
    lv_obj_add_flag(view_awg_config_modal, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(view_awg_config_modal, LV_OBJ_FLAG_SCROLLABLE);

    s_modal = lv_obj_create(view_awg_config_modal);
    lv_obj_set_size(s_modal, MODAL_W, MODAL_H);
    lv_obj_set_pos(s_modal, 0, 0);
    lv_obj_set_style_bg_color(s_modal, lv_color_hex(0x0C0F11), 0);
    lv_obj_set_style_bg_opa(s_modal, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_modal, 1, 0);
    lv_obj_set_style_border_color(s_modal, lv_color_hex(0x5A666C), 0);
    lv_obj_set_style_radius(s_modal, 3, 0);
    lv_obj_set_style_pad_all(s_modal, 0, 0);
    lv_obj_remove_flag(s_modal, LV_OBJ_FLAG_SCROLLABLE);

    create_channel_panel(s_modal, UI_CH_1, 7);
    create_channel_panel(s_modal, UI_CH_2, 291);

    awg_config_modal_btn_close = create_button(s_modal, "X", 548, 1, 24, 22);
    lv_obj_set_style_bg_color(awg_config_modal_btn_close, lv_color_hex(0x30383C), 0);
    lv_obj_set_style_border_color(awg_config_modal_btn_close, lv_color_hex(0x7B898F), 0);

    view_awg_config_modal_update();
    view_awg_config_modal_set_visible(false);
}

void view_awg_config_modal_set_visible(bool visible)
{
    if (!view_awg_config_modal) return;
    if (visible) {
        lv_obj_move_foreground(view_awg_config_modal);
        lv_obj_clear_flag(view_awg_config_modal, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(view_awg_config_modal, LV_OBJ_FLAG_HIDDEN);
    }
}

void view_awg_config_modal_set_freq_mode(ui_channel_t channel, bool period_mode)
{
    if (channel >= UI_CH_COUNT) return;
    s_period_mode[channel] = period_mode;
    view_awg_config_modal_update();
}

void view_awg_config_modal_set_level_mode(ui_channel_t channel, bool high_low_mode)
{
    if (channel >= UI_CH_COUNT) return;
    s_high_low_mode[channel] = high_low_mode;
    view_awg_config_modal_update();
}

bool view_awg_config_modal_get_freq_mode(ui_channel_t channel)
{
    return channel < UI_CH_COUNT && s_period_mode[channel];
}

bool view_awg_config_modal_get_level_mode(ui_channel_t channel)
{
    return channel < UI_CH_COUNT && s_high_low_mode[channel];
}

bool view_awg_config_modal_is_visible(void)
{
    return view_awg_config_modal &&
           !lv_obj_has_flag(view_awg_config_modal, LV_OBJ_FLAG_HIDDEN);
}

void view_awg_config_modal_set_numeric_edit(ui_channel_t channel, int target,
                                            const char *value,
                                            const char *unit,
                                            bool active)
{
    s_edit_active = active && channel < UI_CH_COUNT &&
                    target > AWG_NUMERIC_INPUT_NONE &&
                    target <= AWG_NUMERIC_INPUT_PHASE;
    if (s_edit_active) {
        s_edit_channel = channel;
        s_edit_target = target;
        snprintf(s_edit_value, sizeof(s_edit_value), "%s", value ? value : "");
        snprintf(s_edit_unit, sizeof(s_edit_unit), "%s", unit ? unit : "");
    } else {
        s_edit_target = AWG_NUMERIC_INPUT_NONE;
        s_edit_value[0] = '\0';
        s_edit_unit[0] = '\0';
    }
    view_awg_config_modal_update();
}

void view_awg_config_modal_set_numeric_unit(ui_channel_t channel, int target,
                                            const char *unit,
                                            float multiplier)
{
    if (channel >= UI_CH_COUNT ||
        target <= AWG_NUMERIC_INPUT_NONE ||
        target > AWG_NUMERIC_INPUT_PHASE) {
        return;
    }
    s_unit_pinned[channel][target] = true;
    snprintf(s_display_unit[channel][target],
             sizeof(s_display_unit[channel][target]),
             "%s", unit ? unit : "");
    s_display_multiplier[channel][target] = multiplier != 0.0f ? multiplier : 1.0f;
}

void view_awg_config_modal_update(void)
{
    if (!s_modal) return;
    perf_note_awg_config_update();

    awg_state_t state;
    awg_data_snapshot(&state);
    ui_channel_t selected = state.selected_channel < UI_CH_COUNT
                                ? state.selected_channel
                                : UI_CH_1;

    for (int ch = 0; ch < UI_CH_COUNT; ch++) {
        ui_channel_t channel = (ui_channel_t)ch;
        uint32_t color = channel_color(channel);
        uint32_t dim = channel_dim_color(channel);
        awg_wave_type_t wave = state.wave_type[ch];
        char text[40];

        lv_obj_set_style_border_width(awg_config_modal_panels[ch], selected == channel ? 2 : 1, 0);
        lv_obj_set_style_border_color(awg_config_modal_panels[ch],
                                      lv_color_hex(selected == channel ? color : dim), 0);
        lv_obj_set_style_bg_color(awg_config_modal_panels[ch],
                                  lv_color_hex(selected == channel ? 0x1C2226 : 0x181D20), 0);

        uint16_t wave_selected = wave < AWG_WAVE_COUNT ? (uint16_t)wave : 0;
        if (lv_dropdown_get_selected(awg_config_modal_wave_btns[ch]) != wave_selected) {
            lv_dropdown_set_selected(awg_config_modal_wave_btns[ch], wave_selected);
        }
        lv_obj_set_style_border_color(awg_config_modal_wave_btns[ch], lv_color_hex(color), 0);
        lv_obj_set_style_text_color(awg_config_modal_wave_btns[ch],
                                    lv_color_hex(color), 0);
        lv_obj_set_style_text_color(lv_obj_get_child(s_mode_btns[ch], 0),
                                    lv_color_hex(color), 0);

        style_value_state(awg_config_modal_freq_values[ch],
                          is_editing(channel, AWG_NUMERIC_INPUT_FREQUENCY), color);
        style_value_state(awg_config_modal_vpp_values[ch],
                          is_editing(channel, AWG_NUMERIC_INPUT_AMPLITUDE), color);
        style_value_state(awg_config_modal_offset_values[ch],
                          is_editing(channel, AWG_NUMERIC_INPUT_OFFSET), color);
        style_value_state(awg_config_modal_phase_values[ch],
                          is_editing(channel, AWG_NUMERIC_INPUT_PHASE), color);
        style_mode_button(awg_config_modal_freq_mode_btns[ch][0],
                          !s_period_mode[channel], color);
        style_mode_button(awg_config_modal_freq_mode_btns[ch][1],
                          s_period_mode[channel], color);
        style_mode_button(awg_config_modal_level_mode_btns[ch][0],
                          !s_high_low_mode[channel], color);
        style_mode_button(awg_config_modal_level_mode_btns[ch][1],
                          !s_high_low_mode[channel], color);
        style_mode_button(awg_config_modal_level_mode_btns[ch][2],
                          s_high_low_mode[channel], color);
        style_mode_button(awg_config_modal_level_mode_btns[ch][3],
                          s_high_low_mode[channel], color);

        if (is_editing(channel, AWG_NUMERIC_INPUT_FREQUENCY) ||
            is_editing(channel, AWG_NUMERIC_INPUT_PERIOD)) {
            format_edit_text(text, sizeof(text));
            lv_label_set_text(lv_obj_get_child(awg_config_modal_freq_values[ch], 0),
                              text);
            lv_label_set_text(s_freq_unit_labels[ch], s_edit_unit);
        } else {
            float value = state.data[ch][AWG_PARAM_FREQ];
            const char *unit = frequency_unit(value);
            float multiplier = frequency_multiplier(value);
            int unit_target = AWG_NUMERIC_INPUT_FREQUENCY;
            if (s_period_mode[channel]) {
                value = value > 0.0f ? 1.0f / value : 0.0f;
                unit = time_unit(value);
                multiplier = time_multiplier(value);
                unit_target = AWG_NUMERIC_INPUT_PERIOD;
            }
            get_pinned_unit(channel, unit_target, &unit, &multiplier);
            format_fixed_significant(text, sizeof(text), value / multiplier, 6);
            lv_label_set_text(lv_obj_get_child(awg_config_modal_freq_values[ch], 0), text);
            lv_label_set_text(s_freq_unit_labels[ch], unit);
        }

        if (is_editing(channel, AWG_NUMERIC_INPUT_AMPLITUDE) ||
            is_editing(channel, AWG_NUMERIC_INPUT_HIGH)) {
            format_edit_text(text, sizeof(text));
            lv_label_set_text(lv_obj_get_child(awg_config_modal_vpp_values[ch], 0),
                              text);
            lv_label_set_text(s_vpp_unit_labels[ch], s_edit_unit);
        } else {
            float value = s_high_low_mode[channel]
                              ? state.data[ch][AWG_PARAM_OFFSET] + state.data[ch][AWG_PARAM_VPP] / 2.0f
                              : state.data[ch][AWG_PARAM_VPP];
            const char *unit = "Vpp";
            float multiplier = 1.0f;
            int unit_target = s_high_low_mode[channel] ? AWG_NUMERIC_INPUT_HIGH
                                                       : AWG_NUMERIC_INPUT_AMPLITUDE;
            if (s_high_low_mode[channel]) unit = "Vdc";
            get_pinned_unit(channel, unit_target, &unit, &multiplier);
            format_fixed_significant(text, sizeof(text), value / multiplier, 4);
            lv_label_set_text(lv_obj_get_child(awg_config_modal_vpp_values[ch], 0), text);
            lv_label_set_text(s_vpp_unit_labels[ch], unit);
        }

        if (is_editing(channel, AWG_NUMERIC_INPUT_OFFSET) ||
            is_editing(channel, AWG_NUMERIC_INPUT_LOW)) {
            format_edit_text(text, sizeof(text));
            lv_label_set_text(lv_obj_get_child(awg_config_modal_offset_values[ch], 0),
                              text);
            lv_label_set_text(s_offset_unit_labels[ch], s_edit_unit);
        } else {
            float value = s_high_low_mode[channel]
                              ? state.data[ch][AWG_PARAM_OFFSET] - state.data[ch][AWG_PARAM_VPP] / 2.0f
                              : state.data[ch][AWG_PARAM_OFFSET];
            const char *unit = "Vdc";
            float multiplier = 1.0f;
            int unit_target = s_high_low_mode[channel] ? AWG_NUMERIC_INPUT_LOW
                                                       : AWG_NUMERIC_INPUT_OFFSET;
            get_pinned_unit(channel, unit_target, &unit, &multiplier);
            format_fixed_significant(text, sizeof(text), value / multiplier, 4);
            lv_label_set_text(lv_obj_get_child(awg_config_modal_offset_values[ch], 0), text);
            lv_label_set_text(s_offset_unit_labels[ch], unit);
        }

        if (is_editing(channel, AWG_NUMERIC_INPUT_PHASE)) {
            char value_text[32];
            format_edit_text(value_text, sizeof(value_text));
            snprintf(text, sizeof(text), "%s %s", value_text,
                     s_edit_unit[0] ? s_edit_unit : "deg");
            lv_label_set_text(lv_obj_get_child(awg_config_modal_phase_values[ch], 0), text);
        } else {
            char phase_text[32];
            format_fixed_significant(phase_text, sizeof(phase_text),
                                     model_awg_config_modal_get_phase(channel), 4);
            snprintf(text, sizeof(text), "%s deg", phase_text);
            lv_label_set_text(lv_obj_get_child(awg_config_modal_phase_values[ch], 0), text);
        }

        lv_label_set_text(lv_obj_get_child(awg_config_modal_output_btns[ch], 0),
                          state.ch_enabled[ch] ? "ON" : "OFF");
        lv_obj_set_style_text_color(lv_obj_get_child(awg_config_modal_output_btns[ch], 0),
                                    lv_color_hex(state.ch_enabled[ch] ? color : dim), 0);
        lv_obj_set_style_text_color(s_channel_labels[ch],
                                    lv_color_hex(state.ch_enabled[ch] ? color : dim), 0);

        update_preview(channel, wave);
        lv_obj_set_style_line_color(s_preview_lines[ch], lv_color_hex(color), 0);
    }
}

static void awg_config_modal_init_cb(lv_obj_t *screen)
{
    awg_data_init_once();
    model_awg_config_modal_init();
    view_awg_config_modal_init(screen);
}

UI_MODULE_REGISTER(awg_config_modal) = {
    .name = "awg_config_modal",
    .init = awg_config_modal_init_cb,
    .update = NULL,
    .event_init = event_init_awg_config_modal,
    .update_period_ms = 0,
};
