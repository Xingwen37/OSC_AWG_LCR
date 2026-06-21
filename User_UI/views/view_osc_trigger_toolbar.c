#include "view_osc_trigger_toolbar.h"

#include "common/ui_conf.h"
#include "data/osc_data.h"
#include <stdio.h>

#define OSC_TOOLBAR_W 140
#define OSC_TOOLBAR_H 360
#define OSC_STEP_BTN_W 32
#define OSC_STEP_BTN_H 40

lv_obj_t *osc_trigger_btn_mode[OSC_TRIGGER_MODE_COUNT];
lv_obj_t *osc_trigger_btn_source[OSC_TRIGGER_SOURCE_COUNT];
lv_obj_t *osc_trigger_btn_slope[OSC_TRIGGER_SLOPE_COUNT];
lv_obj_t *osc_trigger_btn_level_dec;
lv_obj_t *osc_trigger_btn_level_inc;

lv_obj_t *osc_trigger_value_level;
static lv_obj_t *s_status_value;

static const char *s_source_text[OSC_TRIGGER_SOURCE_COUNT] = {
    "CH1", "CH2"
};

static const char *s_slope_text[OSC_TRIGGER_SLOPE_COUNT] = {
    "Rising", "Falling"
};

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

static void format_volts(char *buf, size_t len, float value)
{
    float abs_v = value < 0.0f ? -value : value;
    const char *sign = value < 0.0f ? "-" : "";

    if (abs_v < 1.0f) {
        snprintf(buf, len, "%s%d mV", sign, (int)(abs_v * 1000.0f + 0.5f));
    } else if (abs_v < 10.0f) {
        snprintf(buf, len, "%s%.2g V", sign, abs_v);
    } else {
        snprintf(buf, len, "%s%.0f V", sign, abs_v);
    }
}

lv_obj_t *view_create_osc_toolbar_trigger(lv_obj_t *parent)
{
    lv_obj_t *container = create_container(parent);

    create_label(container, "TRIGGER", 4, 2);

    create_label(container, "Mode", 4, 22);
    osc_trigger_btn_mode[OSC_TRIGGER_MODE_AUTO] = create_button(container, "Auto", 4, 40, 64, 40);
    osc_trigger_btn_mode[OSC_TRIGGER_MODE_NORMAL] = create_button(container, "Normal", 70, 40, 64, 40);
    osc_trigger_btn_mode[OSC_TRIGGER_MODE_SINGLE] = create_button(container, "Single", 4, 84, 130, 40);

    create_label(container, "Source", 4, 128);
    for (int i = 0; i < OSC_TRIGGER_SOURCE_COUNT; i++) {
        osc_trigger_btn_source[i] = create_button(container, s_source_text[i], 4 + i * 66, 146, 64, 40);
    }

    create_label(container, "Slope", 4, 190);
    for (int i = 0; i < OSC_TRIGGER_SLOPE_COUNT; i++) {
        osc_trigger_btn_slope[i] = create_button(container, s_slope_text[i], 4 + i * 66, 208, 64, 40);
    }

    create_label(container, "Level", 4, 252);
    osc_trigger_btn_level_dec = create_button(container, "-", 4, 270, OSC_STEP_BTN_W, OSC_STEP_BTN_H);
    osc_trigger_value_level = create_value_label(container, 39, 277);
    osc_trigger_btn_level_inc = create_button(container, "+", 103, 270, OSC_STEP_BTN_W, OSC_STEP_BTN_H);

    create_label(container, "Status", 4, 320);
    s_status_value = create_value_label(container, 68, 320);
    lv_obj_set_size(s_status_value, 66, 24);

    view_osc_trigger_toolbar_update(container);
    return container;
}

void view_osc_trigger_toolbar_update(lv_obj_t *container)
{
    (void)container;

    osc_state_t s;
    osc_data_snapshot(&s);

    osc_trigger_mode_t mode = s.trigger_mode;
    osc_trigger_source_t source = s.trigger_source;
    osc_trigger_slope_t slope = s.trigger_slope;
    if (mode >= OSC_TRIGGER_MODE_COUNT) mode = OSC_TRIGGER_MODE_AUTO;
    if (source >= OSC_TRIGGER_SOURCE_COUNT) source = OSC_TRIGGER_SOURCE_CH1;
    if (slope >= OSC_TRIGGER_SLOPE_COUNT) slope = OSC_TRIGGER_SLOPE_RISING;

    ui_channel_t ch = (source == OSC_TRIGGER_SOURCE_CH2) ? UI_CH_2 : UI_CH_1;
    for (int i = 0; i < OSC_TRIGGER_MODE_COUNT; i++) {
        bool selected = i == mode;
        lv_obj_t *label = lv_obj_get_child(osc_trigger_btn_mode[i], 0);
        lv_obj_set_style_bg_color(osc_trigger_btn_mode[i],
                                  lv_color_hex(selected ? 0x424252 : UI_COLOR_BTN_DIM), 0);
        lv_obj_set_style_border_color(osc_trigger_btn_mode[i],
                                      lv_color_hex(selected ? UI_BTN_COLOR_WHITE : UI_COLOR_BG_MAIN), 0);
        lv_obj_set_style_text_color(label,
                                    lv_color_hex(selected ? UI_BTN_COLOR_WHITE : 0xA8A8B8), 0);
    }
    for (int i = 0; i < OSC_TRIGGER_SOURCE_COUNT; i++) {
        uint32_t color = i == OSC_TRIGGER_SOURCE_CH1 ? UI_OSC_COLOR_CH1 : UI_OSC_COLOR_CH2;
        uint32_t dim = i == OSC_TRIGGER_SOURCE_CH1 ? UI_OSC_COLOR_CH1_DIM : UI_OSC_COLOR_CH2_DIM;
        bool selected = i == source;
        lv_obj_t *label = lv_obj_get_child(osc_trigger_btn_source[i], 0);
        lv_obj_set_style_bg_color(osc_trigger_btn_source[i],
                                  lv_color_hex(selected ? 0x424252 : UI_COLOR_BTN_DIM), 0);
        lv_obj_set_style_border_color(osc_trigger_btn_source[i], lv_color_hex(selected ? color : dim), 0);
        lv_obj_set_style_text_color(label, lv_color_hex(selected ? color : dim), 0);
    }
    for (int i = 0; i < OSC_TRIGGER_SLOPE_COUNT; i++) {
        bool selected = i == slope;
        lv_obj_t *label = lv_obj_get_child(osc_trigger_btn_slope[i], 0);
        lv_obj_set_style_bg_color(osc_trigger_btn_slope[i],
                                  lv_color_hex(selected ? 0x424252 : UI_COLOR_BTN_DIM), 0);
        lv_obj_set_style_border_color(osc_trigger_btn_slope[i],
                                      lv_color_hex(selected ? UI_BTN_COLOR_WHITE : UI_COLOR_BG_MAIN), 0);
        lv_obj_set_style_text_color(label,
                                    lv_color_hex(selected ? UI_BTN_COLOR_WHITE : 0xA8A8B8), 0);
    }

    char text[24];
    format_volts(text, sizeof(text), s.trigger_level[ch]);
    lv_label_set_text(osc_trigger_value_level, text);

    lv_label_set_text(s_status_value, s.is_running ? "RUN" : "STOP");
    lv_obj_set_style_text_color(s_status_value,
                                lv_color_hex(s.is_running ? UI_BTN_COLOR_RUN : UI_BTN_COLOR_STOP),
                                0);
}
