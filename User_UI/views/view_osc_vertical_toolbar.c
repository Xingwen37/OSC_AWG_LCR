#include "view_osc_vertical_toolbar.h"

#include "common/ui_conf.h"
#include "common/ui_osc_meta.h"
#include "data/osc_data.h"
#include <stdio.h>

#define OSC_TOOLBAR_W 140
#define OSC_TOOLBAR_H 360
#define OSC_STEP_BTN_W 32
#define OSC_STEP_BTN_H 48

lv_obj_t *osc_vertical_btn_ch[UI_CH_COUNT];
lv_obj_t *osc_vertical_btn_scale_dec;
lv_obj_t *osc_vertical_btn_scale_inc;
lv_obj_t *osc_vertical_btn_offset_dec;
lv_obj_t *osc_vertical_btn_offset_inc;
lv_obj_t *osc_vertical_btn_coupling[OSC_COUPLING_COUNT];
lv_obj_t *osc_vertical_value_scale;
lv_obj_t *osc_vertical_value_offset;

static lv_obj_t *create_container(lv_obj_t *parent)
{
    lv_obj_t *container = lv_obj_create(parent);
    lv_obj_set_size(container, OSC_TOOLBAR_W, OSC_TOOLBAR_H);
    lv_obj_set_style_bg_color(container, lv_color_hex(UI_COLOR_BG_PANEL), 0);
    lv_obj_set_style_border_width(container, 0, 0);
    lv_obj_set_style_pad_all(container, 6, 0);
    lv_obj_set_style_radius(container, 0, 0);
    lv_obj_align(container, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_remove_flag(container, LV_OBJ_FLAG_SCROLLABLE);
    return container;
}

static lv_obj_t *create_label(lv_obj_t *parent, const char *text, int32_t x, int32_t y)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(0xA8A8B8), 0);
    lv_obj_set_style_text_font(label, &font_montserrat_14, 0);
    lv_obj_set_pos(label, x, y);
    return label;
}

static lv_obj_t *create_button(lv_obj_t *parent, const char *text, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COLOR_BTN_DIM), 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_set_style_shadow_opa(btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(btn, 3, 0);
    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(label);
    return btn;
}

static lv_obj_t *create_value_label(lv_obj_t *parent, int32_t x, int32_t y)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_size(label, 62, 26);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(UI_BTN_COLOR_WHITE), 0);
    lv_obj_set_style_text_font(label, &font_montserrat_14, 0);
    lv_obj_add_flag(label, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(label, 6);
    return label;
}

static void format_volts(char *buf, size_t len, float value, const char *suffix)
{
    float abs_v = value < 0.0f ? -value : value;
    const char *sign = value < 0.0f ? "-" : "";

    if (abs_v < 1.0f) {
        snprintf(buf, len, "%s%d mV%s", sign, (int)(abs_v * 1000.0f + 0.5f), suffix);
    } else if (abs_v < 10.0f) {
        snprintf(buf, len, "%s%.2g V%s", sign, abs_v, suffix);
    } else {
        snprintf(buf, len, "%s%.0f V%s", sign, abs_v, suffix);
    }
}

lv_obj_t *view_create_osc_toolbar_vertical(lv_obj_t *parent)
{
    lv_obj_t *container = create_container(parent);

    create_label(container, "VERTICAL", 4, 2);

    osc_vertical_btn_ch[UI_CH_1] = create_button(container, "CH1", 4, 24, 64, 48);
    osc_vertical_btn_ch[UI_CH_2] = create_button(container, "CH2", 70, 24, 64, 48);

    create_label(container, "Scale", 4, 76);
    osc_vertical_btn_scale_dec = create_button(container, "-", 4, 94, OSC_STEP_BTN_W, OSC_STEP_BTN_H);
    osc_vertical_value_scale = create_value_label(container, 39, 105);
    osc_vertical_btn_scale_inc = create_button(container, "+", 103, 94, OSC_STEP_BTN_W, OSC_STEP_BTN_H);

    create_label(container, "Offset", 4, 146);
    osc_vertical_btn_offset_dec = create_button(container, "-", 4, 164, OSC_STEP_BTN_W, OSC_STEP_BTN_H);
    osc_vertical_value_offset = create_value_label(container, 39, 175);
    osc_vertical_btn_offset_inc = create_button(container, "+", 103, 164, OSC_STEP_BTN_W, OSC_STEP_BTN_H);

    create_label(container, "Coupling", 4, 216);
    osc_vertical_btn_coupling[OSC_COUPLING_DC] = create_button(container, "DC", 4, 234, 64, 46);
    osc_vertical_btn_coupling[OSC_COUPLING_AC] = create_button(container, "AC", 70, 234, 64, 46);
    osc_vertical_btn_coupling[OSC_COUPLING_GND] = create_button(container, "GND", 4, 284, 130, 46);

    view_osc_vertical_toolbar_update(container);
    return container;
}

void view_osc_vertical_toolbar_update(lv_obj_t *container)
{
    (void)container;

    osc_state_t s;
    osc_data_snapshot(&s);
    ui_channel_t ch = s.selected_channel;
    if (ch >= UI_CH_COUNT) ch = UI_CH_1;

    for (int i = 0; i < UI_CH_COUNT; i++) {
        uint32_t color = (i == UI_CH_1) ? UI_OSC_COLOR_CH1 : UI_OSC_COLOR_CH2;
        uint32_t dim = (i == UI_CH_1) ? UI_OSC_COLOR_CH1_DIM : UI_OSC_COLOR_CH2_DIM;
        lv_obj_t *label = lv_obj_get_child(osc_vertical_btn_ch[i], 0);
        lv_obj_set_style_bg_color(osc_vertical_btn_ch[i],
                                  lv_color_hex(i == ch ? 0x424252 : UI_COLOR_BTN_DIM), 0);
        lv_obj_set_style_border_color(osc_vertical_btn_ch[i], lv_color_hex(i == ch ? color : dim), 0);
        lv_obj_set_style_text_color(label, lv_color_hex(i == ch ? color : dim), 0);
    }

    char text[24];
    format_volts(text, sizeof(text), s.voltage_scale[ch], "/div");
    lv_label_set_text(osc_vertical_value_scale, text);
    format_volts(text, sizeof(text), s.voltage_offset[ch], "");
    lv_label_set_text(osc_vertical_value_offset, text);

    osc_coupling_t coupling = s.coupling[ch];
    if (coupling >= OSC_COUPLING_COUNT) coupling = OSC_COUPLING_DC;
    uint32_t selected_color = osc_selected_channel_color_get();
    for (int i = 0; i < OSC_COUPLING_COUNT; i++) {
        bool selected = i == coupling;
        lv_obj_t *label = lv_obj_get_child(osc_vertical_btn_coupling[i], 0);
        lv_obj_set_style_bg_color(osc_vertical_btn_coupling[i],
                                  lv_color_hex(selected ? 0x424252 : UI_COLOR_BTN_DIM), 0);
        lv_obj_set_style_border_color(osc_vertical_btn_coupling[i],
                                      lv_color_hex(selected ? selected_color : UI_COLOR_BG_MAIN), 0);
        lv_obj_set_style_text_color(label,
                                    lv_color_hex(selected ? selected_color : 0xA8A8B8), 0);
    }
}
