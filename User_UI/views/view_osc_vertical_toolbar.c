#include "view_osc_vertical_toolbar.h"

#include "common/osc_format.h"
#include "common/ui_conf.h"
#include "common/ui_osc_meta.h"
#include "data/osc_data.h"
#include <stdio.h>

#define OSC_TOOLBAR_W 94
#define OSC_TOOLBAR_H 174
#define BTN_H 24
#define STEP_W 1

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
    lv_obj_set_style_bg_color(container, lv_color_hex(0x1E1E29), 0);
    lv_obj_set_style_border_width(container, 1, 0);
    lv_obj_set_style_border_color(container, lv_color_hex(0x50505C), 0);
    lv_obj_set_style_pad_all(container, 0, 0);
    lv_obj_set_style_radius(container, 4, 0);
    lv_obj_remove_flag(container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(container, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    return container;
}

static lv_obj_t *create_title_label(lv_obj_t *parent, const char *text)
{
    lv_obj_t *tag = lv_obj_create(parent);
    lv_obj_set_size(tag, 18, 158);
    lv_obj_set_pos(tag, 72, 8);
    lv_obj_set_style_bg_color(tag, lv_color_hex(0xD9DEE8), 0);
    lv_obj_set_style_border_width(tag, 0, 0);
    lv_obj_set_style_radius(tag, 2, 0);
    lv_obj_set_style_pad_all(tag, 0, 0);
    lv_obj_remove_flag(tag, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *label = lv_label_create(tag);
    lv_obj_set_size(label, 18, 158);
    lv_obj_set_pos(label, 0, 20);
    lv_label_set_text(label, text);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0x4A4A56), 0);
    lv_obj_set_style_text_line_space(label, 0, 0);
    return tag;
}

static lv_obj_t *create_button(lv_obj_t *parent, const char *text, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x2B2B36), 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(0x555563), 0);
    lv_obj_set_style_shadow_opa(btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(btn, 3, 0);
    lv_obj_set_style_pad_all(btn, 0, 0);
    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(label, w - 2);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
    lv_obj_center(label);
    return btn;
}

static lv_obj_t *create_value_label(lv_obj_t *parent, int32_t x, int32_t y, int32_t w)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_size(label, w, BTN_H);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_style_bg_color(label, lv_color_hex(0x2B2B36), 0);
    lv_obj_set_style_bg_opa(label, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(label, 1, 0);
    lv_obj_set_style_border_color(label, lv_color_hex(0x666675), 0);
    lv_obj_set_style_radius(label, 3, 0);
    lv_obj_set_style_pad_top(label, 6, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(UI_BTN_COLOR_WHITE), 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    lv_obj_add_flag(label, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(label, 5);
    return label;
}

lv_obj_t *view_create_osc_toolbar_vertical(lv_obj_t *parent)
{
    lv_obj_t *container = create_container(parent);

    create_title_label(container, "V\ne\nr\nt\ni\nc\na\nl");
    osc_vertical_value_offset = create_value_label(container, 6, 8, 60);
    lv_label_set_text(osc_vertical_value_offset, "V Pos");
    osc_vertical_value_scale = create_value_label(container, 6, 42, 60);
    lv_label_set_text(osc_vertical_value_scale, "V Scale");

    osc_vertical_btn_ch[UI_CH_1] = create_button(container, "CH1", 6, 84, 44, BTN_H);
    osc_vertical_btn_ch[UI_CH_2] = create_button(container, "CH2", 6, 114, 44, BTN_H);
    create_button(container, "Math", 6, 144, 50, BTN_H);

    osc_vertical_btn_scale_dec = create_button(container, "-", 0, 0, STEP_W, STEP_W);
    osc_vertical_btn_scale_inc = create_button(container, "+", 0, 0, STEP_W, STEP_W);
    osc_vertical_btn_offset_dec = create_button(container, "-", 0, 0, STEP_W, STEP_W);
    osc_vertical_btn_offset_inc = create_button(container, "+", 0, 0, STEP_W, STEP_W);
    lv_obj_add_flag(osc_vertical_btn_scale_dec, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_vertical_btn_scale_inc, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_vertical_btn_offset_dec, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_vertical_btn_offset_inc, LV_OBJ_FLAG_HIDDEN);

    for (int i = 0; i < OSC_COUPLING_COUNT; i++) {
        osc_vertical_btn_coupling[i] = create_button(container, i == OSC_COUPLING_GND ? "G" : (i == OSC_COUPLING_DC ? "DC" : "AC"), 0, 0, 1, 1);
        lv_obj_add_flag(osc_vertical_btn_coupling[i], LV_OBJ_FLAG_HIDDEN);
    }

    view_osc_vertical_toolbar_update(container);
    return container;
}

void view_osc_vertical_toolbar_update(lv_obj_t *container)
{
    (void)container;

    osc_state_t s;
    char text[32];
    osc_data_snapshot(&s);
    ui_channel_t ch = s.selected_channel;
    if (ch >= UI_CH_COUNT) ch = UI_CH_1;

    for (int i = 0; i < UI_CH_COUNT; i++) {
        uint32_t color = (i == UI_CH_1) ? UI_OSC_COLOR_CH1 : UI_OSC_COLOR_CH2;
        uint32_t dim = (i == UI_CH_1) ? UI_OSC_COLOR_CH1_DIM : UI_OSC_COLOR_CH2_DIM;
        lv_obj_t *label = lv_obj_get_child(osc_vertical_btn_ch[i], 0);
        lv_obj_set_style_bg_color(osc_vertical_btn_ch[i], lv_color_hex(i == ch ? 0x424252 : 0x2B2B36), 0);
        lv_obj_set_style_border_color(osc_vertical_btn_ch[i], lv_color_hex(i == ch ? color : dim), 0);
        lv_obj_set_style_text_color(label, lv_color_hex(i == ch ? color : dim), 0);
    }

    osc_format_voltage_with_suffix(text, sizeof(text), s.voltage_scale[ch], "/div");
    lv_label_set_text(osc_vertical_value_scale, text);
    osc_format_voltage_signed(text, sizeof(text), s.voltage_offset[ch]);
    lv_label_set_text(osc_vertical_value_offset, text);

    osc_coupling_t coupling = s.coupling[ch];
    if (coupling >= OSC_COUPLING_COUNT) coupling = OSC_COUPLING_DC;
    uint32_t selected_color = osc_selected_channel_color_get();
    for (int i = 0; i < OSC_COUPLING_COUNT; i++) {
        bool selected = i == coupling;
        lv_obj_t *label = lv_obj_get_child(osc_vertical_btn_coupling[i], 0);
        lv_obj_set_style_bg_color(osc_vertical_btn_coupling[i], lv_color_hex(selected ? 0x424252 : 0x2B2B36), 0);
        lv_obj_set_style_border_color(osc_vertical_btn_coupling[i], lv_color_hex(selected ? selected_color : 0x555563), 0);
        lv_obj_set_style_text_color(label, lv_color_hex(selected ? selected_color : 0xA8A8B8), 0);
    }
}
