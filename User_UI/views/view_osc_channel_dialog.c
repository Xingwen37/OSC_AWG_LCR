#include "view_osc_channel_dialog.h"

#include "common/ui_osc_meta.h"
#include "core/ui_module.h"
#include "models/model_osc_channel_dialog.h"
#include <stdio.h>

#define DIALOG_W 560
#define DIALOG_H 300

extern void event_init_osc_channel_dialog(void);

lv_obj_t *osc_channel_dialog_root;
lv_obj_t *osc_channel_dialog_close_btn;
lv_obj_t *osc_channel_dialog_tabs[UI_CH_COUNT];
lv_obj_t *osc_channel_dialog_display_btns[2];
lv_obj_t *osc_channel_dialog_scale_dec_btn;
lv_obj_t *osc_channel_dialog_scale_value;
lv_obj_t *osc_channel_dialog_scale_inc_btn;
lv_obj_t *osc_channel_dialog_offset_dec_btn;
lv_obj_t *osc_channel_dialog_offset_value;
lv_obj_t *osc_channel_dialog_offset_inc_btn;
lv_obj_t *osc_channel_dialog_probe_gain_btn;
lv_obj_t *osc_channel_dialog_measure_btn;
lv_obj_t *osc_channel_dialog_coupling_btns[OSC_COUPLING_COUNT];

static lv_obj_t *s_dialog;
static lv_obj_t *s_chain_coupling[OSC_COUPLING_COUNT];
static lv_obj_t *s_status_label;

static uint32_t channel_color(ui_channel_t ch)
{
    return ch == UI_CH_2 ? UI_OSC_COLOR_CH2 : UI_OSC_COLOR_CH1;
}

static uint32_t channel_dim_color(ui_channel_t ch)
{
    return ch == UI_CH_2 ? UI_OSC_COLOR_CH2_DIM : UI_OSC_COLOR_CH1_DIM;
}

static lv_obj_t *create_label(lv_obj_t *parent, const char *text,
                              int32_t x, int32_t y, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(label, &font_montserrat_14, 0);
    return label;
}

static lv_obj_t *create_button(lv_obj_t *parent, const char *text,
                               int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_pos(button, x, y);
    lv_obj_set_size(button, w, h);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x2A343A), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(button, 1, 0);
    lv_obj_set_style_border_color(button, lv_color_hex(0x58666D), 0);
    lv_obj_set_style_radius(button, 4, 0);
    lv_obj_set_style_shadow_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(button, 0, 0);
    lv_obj_remove_flag(button, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(0xD8E0E4), 0);
    lv_obj_set_style_text_font(label, &font_montserrat_14, 0);
    lv_obj_center(label);
    return button;
}

static lv_obj_t *create_value_button(lv_obj_t *parent, int32_t x, int32_t y, int32_t w)
{
    lv_obj_t *button = create_button(parent, "", x, y, w, 30);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x172126), 0);
    lv_obj_set_style_border_color(button, lv_color_hex(0x65747B), 0);
    lv_obj_t *label = lv_obj_get_child(button, 0);
    lv_obj_set_width(label, w - 8);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    return button;
}

static lv_obj_t *create_block(lv_obj_t *parent, const char *text,
                              int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *block = lv_obj_create(parent);
    lv_obj_set_pos(block, x, y);
    lv_obj_set_size(block, w, h);
    lv_obj_set_style_bg_color(block, lv_color_hex(0x53636A), 0);
    lv_obj_set_style_border_width(block, 1, 0);
    lv_obj_set_style_border_color(block, lv_color_hex(0x708087), 0);
    lv_obj_set_style_radius(block, 3, 0);
    lv_obj_set_style_pad_all(block, 0, 0);
    lv_obj_remove_flag(block, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *label = lv_label_create(block);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(0x172126), 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
    lv_obj_center(label);
    return block;
}

static void create_wire(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *wire = lv_obj_create(parent);
    lv_obj_set_pos(wire, x, y);
    lv_obj_set_size(wire, w, h);
    lv_obj_set_style_bg_color(wire, lv_color_hex(0x829198), 0);
    lv_obj_set_style_border_width(wire, 0, 0);
    lv_obj_set_style_radius(wire, 0, 0);
    lv_obj_set_style_pad_all(wire, 0, 0);
    lv_obj_remove_flag(wire, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
}

static lv_obj_t *create_arrow_button(lv_obj_t *parent, const char *text,
                                     int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *button = create_button(parent, text, x, y, w, h);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x53636A), 0);
    lv_obj_set_style_border_color(button, lv_color_hex(0x708087), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(button, 0), lv_color_hex(0x172126), 0);
    return button;
}

static void create_signal_chain(lv_obj_t *parent)
{
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_pos(panel, 16, 140);
    lv_obj_set_size(panel, 528, 110);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x17262B), 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x2F4148), 0);
    lv_obj_set_style_radius(panel, 3, 0);
    lv_obj_set_style_pad_all(panel, 0, 0);
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    create_block(panel, "PROBE", 10, 40, 58, 30);
    create_wire(panel, 68, 54, 20, 2);
    create_wire(panel, 88, 18, 2, 74);

    static const char *coupling_names[OSC_COUPLING_COUNT] = {"DC", "AC", "GND"};
    for (int i = 0; i < OSC_COUPLING_COUNT; i++) {
        s_chain_coupling[i] = create_arrow_button(panel, coupling_names[i],
                                                  100, 5 + i * 34, 44, 26);
        osc_channel_dialog_coupling_btns[i] = s_chain_coupling[i];
        create_wire(panel, 90, 18 + i * 34, 10, 2);
        create_wire(panel, 144, 18 + i * 34, 10, 2);
    }
    create_wire(panel, 154, 18, 2, 74);
    create_wire(panel, 156, 54, 18, 2);
    osc_channel_dialog_probe_gain_btn = create_arrow_button(panel, "x1", 174, 40, 48, 30);
    create_wire(panel, 222, 54, 20, 2);
    create_block(panel, "ADC", 242, 40, 56, 30);
    create_wire(panel, 298, 54, 20, 2);
    create_block(panel, "FILTER", 318, 40, 66, 30);
    create_wire(panel, 384, 54, 18, 2);
    create_arrow_button(panel, "SAMPLE >", 402, 40, 82, 30);
    create_arrow_button(panel, "TRIGER >", 402, 5, 82, 26);
    osc_channel_dialog_measure_btn = create_arrow_button(panel, "MEASURE >", 402, 79, 82, 26);
}

static void format_scale(char *buffer, size_t length, float value)
{
    if (value < 1.0f) snprintf(buffer, length, "%.0f mV/div", value * 1000.0f);
    else snprintf(buffer, length, value < 10.0f ? "%.2g V/div" : "%.0f V/div", value);
}

static void format_offset(char *buffer, size_t length, float value)
{
    float abs_value = value < 0.0f ? -value : value;
    if (abs_value < 1.0f) snprintf(buffer, length, "%.0f mV", value * 1000.0f);
    else snprintf(buffer, length, abs_value < 10.0f ? "%.2f V" : "%.0f V", value);
}

static void style_button_selected(lv_obj_t *button, bool selected, uint32_t color)
{
    lv_obj_t *label = lv_obj_get_child(button, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(selected ? 0x34454B : 0x2A343A), 0);
    lv_obj_set_style_border_color(button, lv_color_hex(selected ? color : 0x58666D), 0);
    lv_obj_set_style_text_color(label, lv_color_hex(selected ? color : 0xAAB5BA), 0);
}

void view_osc_channel_dialog_init(lv_obj_t *screen)
{
    osc_channel_dialog_root = lv_obj_create(screen);
    lv_obj_set_pos(osc_channel_dialog_root, 0, 0);
    lv_obj_set_size(osc_channel_dialog_root, OSC_WAVE_AREA_W, OSC_WAVE_AREA_H);
    lv_obj_set_style_bg_color(osc_channel_dialog_root, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(osc_channel_dialog_root, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(osc_channel_dialog_root, 0, 0);
    lv_obj_set_style_radius(osc_channel_dialog_root, 0, 0);
    lv_obj_set_style_pad_all(osc_channel_dialog_root, 0, 0);
    lv_obj_add_flag(osc_channel_dialog_root, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(osc_channel_dialog_root, LV_OBJ_FLAG_SCROLLABLE);

    s_dialog = lv_obj_create(osc_channel_dialog_root);
    lv_obj_set_size(s_dialog, DIALOG_W, DIALOG_H);
    lv_obj_align(s_dialog, LV_ALIGN_TOP_MID, 0, 26);
    lv_obj_set_style_bg_color(s_dialog, lv_color_hex(0x1B292E), 0);
    lv_obj_set_style_bg_opa(s_dialog, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_dialog, 1, 0);
    lv_obj_set_style_border_color(s_dialog, lv_color_hex(0x53636A), 0);
    lv_obj_set_style_radius(s_dialog, 7, 0);
    lv_obj_set_style_pad_all(s_dialog, 0, 0);
    lv_obj_remove_flag(s_dialog, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *header = lv_obj_create(s_dialog);
    lv_obj_set_pos(header, 0, 0);
    lv_obj_set_size(header, DIALOG_W, 34);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x46575D), 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_radius(header, 6, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_remove_flag(header, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    create_label(header, "Channel Configuration", 14, 8, 0xE7ECEE);
    osc_channel_dialog_close_btn = create_button(header, "X", DIALOG_W - 40, 3, 34, 28);
    lv_obj_set_style_bg_opa(osc_channel_dialog_close_btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(osc_channel_dialog_close_btn, 0, 0);

    osc_channel_dialog_tabs[UI_CH_1] = create_button(s_dialog, "CH1", 16, 42, 96, 30);
    osc_channel_dialog_tabs[UI_CH_2] = create_button(s_dialog, "CH2", 116, 42, 96, 30);

    create_label(s_dialog, "Display", 16, 83, 0xAAB5BA);
    osc_channel_dialog_display_btns[0] = create_button(s_dialog, "OFF", 16, 105, 50, 30);
    osc_channel_dialog_display_btns[1] = create_button(s_dialog, "ON", 66, 105, 50, 30);

    create_label(s_dialog, "Voltage Scale", 140, 83, 0xAAB5BA);
    osc_channel_dialog_scale_dec_btn = create_button(s_dialog, "-", 140, 105, 30, 30);
    osc_channel_dialog_scale_value = create_value_button(s_dialog, 174, 105, 104);
    osc_channel_dialog_scale_inc_btn = create_button(s_dialog, "+", 282, 105, 30, 30);

    create_label(s_dialog, "Voltage Offset", 340, 83, 0xAAB5BA);
    osc_channel_dialog_offset_dec_btn = create_button(s_dialog, "-", 340, 105, 30, 30);
    osc_channel_dialog_offset_value = create_value_button(s_dialog, 374, 105, 104);
    osc_channel_dialog_offset_inc_btn = create_button(s_dialog, "+", 482, 105, 30, 30);

    create_signal_chain(s_dialog);
    create_label(s_dialog, "Signal path", 16, 258, 0x718087);
    s_status_label = create_label(s_dialog, "", 16, 276, 0xAAB5BA);
    lv_obj_set_width(s_status_label, 528);
    lv_obj_set_style_text_align(s_status_label, LV_TEXT_ALIGN_RIGHT, 0);

    view_osc_channel_dialog_update();
    view_osc_channel_dialog_set_visible(false);
}

void view_osc_channel_dialog_set_visible(bool visible)
{
    if (!osc_channel_dialog_root) return;
    if (visible) {
        lv_obj_move_foreground(osc_channel_dialog_root);
        lv_obj_clear_flag(osc_channel_dialog_root, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(osc_channel_dialog_root, LV_OBJ_FLAG_HIDDEN);
    }
}

bool view_osc_channel_dialog_is_visible(void)
{
    return osc_channel_dialog_root &&
           !lv_obj_has_flag(osc_channel_dialog_root, LV_OBJ_FLAG_HIDDEN);
}

void view_osc_channel_dialog_update(void)
{
    if (!s_dialog) return;

    osc_state_t state;
    osc_data_snapshot(&state);
    ui_channel_t channel = state.selected_channel;
    if (channel >= UI_CH_COUNT) channel = UI_CH_1;
    uint32_t color = channel_color(channel);

    for (int i = 0; i < UI_CH_COUNT; i++) {
        style_button_selected(osc_channel_dialog_tabs[i], i == channel, channel_color((ui_channel_t)i));
    }
    style_button_selected(osc_channel_dialog_display_btns[0], !state.ch_enabled[channel], color);
    style_button_selected(osc_channel_dialog_display_btns[1], state.ch_enabled[channel], color);

    char text[32];
    format_scale(text, sizeof(text), state.voltage_scale[channel]);
    lv_label_set_text(lv_obj_get_child(osc_channel_dialog_scale_value, 0), text);
    format_offset(text, sizeof(text), state.voltage_offset[channel]);
    lv_label_set_text(lv_obj_get_child(osc_channel_dialog_offset_value, 0), text);

    osc_coupling_t coupling = state.coupling[channel];
    if (coupling >= OSC_COUPLING_COUNT) coupling = OSC_COUPLING_DC;
    for (int i = 0; i < OSC_COUPLING_COUNT; i++) {
        bool selected = i == coupling;
        lv_obj_set_style_bg_color(s_chain_coupling[i], lv_color_hex(selected ? color : 0x53636A), 0);
        lv_obj_set_style_border_color(s_chain_coupling[i], lv_color_hex(selected ? color : 0x708087), 0);
        lv_obj_set_style_text_color(lv_obj_get_child(s_chain_coupling[i], 0),
                                    lv_color_hex(selected ? 0x10181B : 0x172126), 0);
    }

    bool probe_x10 = model_osc_channel_dialog_get_probe_x10(channel);
    lv_label_set_text(lv_obj_get_child(osc_channel_dialog_probe_gain_btn, 0),
                      probe_x10 ? "x10" : "x1");
    lv_obj_set_style_border_color(osc_channel_dialog_probe_gain_btn, lv_color_hex(color), 0);
    lv_obj_set_style_bg_color(osc_channel_dialog_probe_gain_btn,
                              lv_color_hex(probe_x10 ? 0x44575E : 0x53636A), 0);

    snprintf(text, sizeof(text), "CH%d  %s", (int)channel + 1,
             state.ch_enabled[channel] ? "Display ON" : "Display OFF");
    lv_label_set_text(s_status_label, text);

    uint32_t dim = channel_dim_color(channel);
    lv_obj_set_style_border_color(s_dialog, lv_color_hex(state.ch_enabled[channel] ? color : dim), 0);
}

static void osc_channel_dialog_init_cb(lv_obj_t *screen)
{
    osc_data_init_once();
    model_osc_channel_dialog_init();
    view_osc_channel_dialog_init(screen);
}

static void osc_channel_dialog_update_cb(void)
{
    if (model_osc_channel_dialog_get_visible()) view_osc_channel_dialog_update();
}

UI_MODULE_REGISTER(osc_channel_dialog) = {
    .name = "osc_channel_dialog",
    .init = osc_channel_dialog_init_cb,
    .update = osc_channel_dialog_update_cb,
    .event_init = event_init_osc_channel_dialog,
    .update_period_ms = 33,
};
