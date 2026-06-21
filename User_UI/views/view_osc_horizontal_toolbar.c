#include "view_osc_horizontal_toolbar.h"

#include "common/ui_conf.h"
#include "data/osc_data.h"
#include <stdio.h>

#define OSC_TOOLBAR_W 140
#define OSC_TOOLBAR_H 360
#define OSC_STEP_BTN_W 32
#define OSC_STEP_BTN_H 48

lv_obj_t *osc_horizontal_btn_time_dec;
lv_obj_t *osc_horizontal_btn_time_inc;
lv_obj_t *osc_horizontal_btn_pos_dec;
lv_obj_t *osc_horizontal_btn_pos_inc;
lv_obj_t *osc_horizontal_btn_acquire[OSC_ACQUIRE_COUNT];
lv_obj_t *osc_horizontal_value_time;
lv_obj_t *osc_horizontal_value_pos;
static lv_obj_t *s_sample_value;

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

static void format_time(char *buf, size_t len, float seconds, const char *suffix)
{
    float abs_s = seconds < 0.0f ? -seconds : seconds;
    const char *sign = seconds < 0.0f ? "-" : "";

    if (abs_s < 0.001f) {
        snprintf(buf, len, "%s%.0f us%s", sign, abs_s * 1000000.0f, suffix);
    } else if (abs_s < 1.0f) {
        snprintf(buf, len, "%s%.3g ms%s", sign, abs_s * 1000.0f, suffix);
    } else {
        snprintf(buf, len, "%s%.3g s%s", sign, abs_s, suffix);
    }
}

static void format_rate(char *buf, size_t len, float hz)
{
    if (hz >= 1000000.0f) {
        snprintf(buf, len, "%.3g MSa/s", hz / 1000000.0f);
    } else if (hz >= 1000.0f) {
        snprintf(buf, len, "%.3g kSa/s", hz / 1000.0f);
    } else {
        snprintf(buf, len, "%.0f Sa/s", hz);
    }
}

lv_obj_t *view_create_osc_toolbar_horizontal(lv_obj_t *parent)
{
    lv_obj_t *container = create_container(parent);

    create_label(container, "HORIZONTAL", 4, 2);

    create_label(container, "Time/div", 4, 24);
    osc_horizontal_btn_time_dec = create_button(container, "-", 4, 42, OSC_STEP_BTN_W, OSC_STEP_BTN_H);
    osc_horizontal_value_time = create_value_label(container, 39, 53);
    osc_horizontal_btn_time_inc = create_button(container, "+", 103, 42, OSC_STEP_BTN_W, OSC_STEP_BTN_H);

    create_label(container, "Position", 4, 94);
    osc_horizontal_btn_pos_dec = create_button(container, "-", 4, 112, OSC_STEP_BTN_W, OSC_STEP_BTN_H);
    osc_horizontal_value_pos = create_value_label(container, 39, 123);
    osc_horizontal_btn_pos_inc = create_button(container, "+", 103, 112, OSC_STEP_BTN_W, OSC_STEP_BTN_H);

    create_label(container, "Acquire", 4, 164);
    osc_horizontal_btn_acquire[OSC_ACQUIRE_NORMAL] = create_button(container, "Normal", 4, 182, 64, 46);
    osc_horizontal_btn_acquire[OSC_ACQUIRE_PEAK] = create_button(container, "Peak", 70, 182, 64, 46);
    osc_horizontal_btn_acquire[OSC_ACQUIRE_AVERAGE] = create_button(container, "Average", 4, 232, 130, 46);

    create_label(container, "Sample", 4, 282);
    s_sample_value = create_value_label(container, 4, 304);
    lv_obj_set_size(s_sample_value, 130, 26);

    view_osc_horizontal_toolbar_update(container);
    return container;
}

void view_osc_horizontal_toolbar_update(lv_obj_t *container)
{
    (void)container;

    osc_state_t s;
    osc_data_snapshot(&s);

    char text[28];
    format_time(text, sizeof(text), s.time_scale, "/div");
    lv_label_set_text(osc_horizontal_value_time, text);
    format_time(text, sizeof(text), s.time_offset, "");
    lv_label_set_text(osc_horizontal_value_pos, text);

    osc_acquire_mode_t mode = s.acquire_mode;
    if (mode >= OSC_ACQUIRE_COUNT) mode = OSC_ACQUIRE_NORMAL;
    for (int i = 0; i < OSC_ACQUIRE_COUNT; i++) {
        bool selected = i == mode;
        lv_obj_t *label = lv_obj_get_child(osc_horizontal_btn_acquire[i], 0);
        lv_obj_set_style_bg_color(osc_horizontal_btn_acquire[i],
                                  lv_color_hex(selected ? 0x424252 : UI_COLOR_BTN_DIM), 0);
        lv_obj_set_style_border_color(osc_horizontal_btn_acquire[i],
                                      lv_color_hex(selected ? UI_BTN_COLOR_WHITE : UI_COLOR_BG_MAIN), 0);
        lv_obj_set_style_text_color(label,
                                    lv_color_hex(selected ? UI_BTN_COLOR_WHITE : 0xA8A8B8), 0);
    }

    float sample_rate = s.time_scale > 0.0f ? 10.0f / s.time_scale : 0.0f;
    format_rate(text, sizeof(text), sample_rate);
    lv_label_set_text(s_sample_value, text);
}
