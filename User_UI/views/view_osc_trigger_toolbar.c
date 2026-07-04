#include "view_osc_trigger_toolbar.h"

#include "common/ui_conf.h"
#include "data/osc_data.h"
#include <stdio.h>

#define OSC_TOOLBAR_W 192
#define OSC_TOOLBAR_H 82
#define BTN_H 28
#define STEP_W 1

lv_obj_t *osc_trigger_btn_mode[OSC_TRIGGER_MODE_COUNT];
lv_obj_t *osc_trigger_btn_source[OSC_TRIGGER_SOURCE_COUNT];
lv_obj_t *osc_trigger_btn_slope[OSC_TRIGGER_SLOPE_COUNT];
lv_obj_t *osc_trigger_btn_level_dec;
lv_obj_t *osc_trigger_btn_level_inc;
lv_obj_t *osc_trigger_value_level;
static lv_obj_t *s_status_value;

static const char *s_source_text[OSC_TRIGGER_SOURCE_COUNT] = {"CH1", "CH2"};
static const char *s_slope_text[OSC_TRIGGER_SLOPE_COUNT] = {"_/", "\\_"};

static ui_channel_t trigger_source_channel(const osc_state_t *state)
{
    return state->trigger_source == OSC_TRIGGER_SOURCE_CH2 ? UI_CH_2 : UI_CH_1;
}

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
    return container;
}

static lv_obj_t *create_label(lv_obj_t *parent, const char *text, int32_t x, int32_t y)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(0xAEB0B8), 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
    lv_obj_set_pos(label, x, y);
    return label;
}

static lv_obj_t *create_panel_tag(lv_obj_t *parent, const char *text)
{
    lv_obj_t *tag = lv_obj_create(parent);
    lv_obj_set_size(tag, 54, 18);
    lv_obj_set_pos(tag, 132, 0);
    lv_obj_set_style_bg_color(tag, lv_color_hex(0xD9DEE8), 0);
    lv_obj_set_style_border_width(tag, 0, 0);
    lv_obj_set_style_radius(tag, 2, 0);
    lv_obj_set_style_pad_all(tag, 0, 0);
    lv_obj_remove_flag(tag, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *label = lv_label_create(tag);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0x4A4A56), 0);
    lv_obj_center(label);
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
    lv_obj_set_width(label, w - 4);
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

static void format_volts(char *buf, size_t len, float value)
{
    float abs_v = value < 0.0f ? -value : value;
    const char *sign = value < 0.0f ? "-" : "";

    if (abs_v < 1.0f) {
        snprintf(buf, len, "%s%.0fmV", sign, abs_v * 1000.0f);
    } else if (abs_v < 10.0f) {
        snprintf(buf, len, "%s%.2gV", sign, abs_v);
    } else {
        snprintf(buf, len, "%s%.0fV", sign, abs_v);
    }
}

lv_obj_t *view_create_osc_toolbar_trigger(lv_obj_t *parent)
{
    lv_obj_t *container = create_container(parent);

    create_panel_tag(container, "Trigger");
    s_status_value = create_value_label(container, 6, 2, 36);
    lv_obj_clear_flag(s_status_value, LV_OBJ_FLAG_CLICKABLE);

    osc_trigger_btn_mode[OSC_TRIGGER_MODE_AUTO] = create_button(container, "Auto", 8, 44, 52, BTN_H);
    osc_trigger_btn_mode[OSC_TRIGGER_MODE_NORMAL] = create_button(container, "Norm", 0, 0, 1, 1);
    lv_obj_add_flag(osc_trigger_btn_mode[OSC_TRIGGER_MODE_NORMAL], LV_OBJ_FLAG_HIDDEN);
    osc_trigger_btn_mode[OSC_TRIGGER_MODE_SINGLE] = create_button(container, "Sing", 0, 0, 1, 1);
    lv_obj_add_flag(osc_trigger_btn_mode[OSC_TRIGGER_MODE_SINGLE], LV_OBJ_FLAG_HIDDEN);

    for (int i = 0; i < OSC_TRIGGER_SOURCE_COUNT; i++) {
        osc_trigger_btn_source[i] = create_button(container, s_source_text[i], 0, 0, 1, 1);
        lv_obj_add_flag(osc_trigger_btn_source[i], LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_set_pos(osc_trigger_btn_source[OSC_TRIGGER_SOURCE_CH1], 128, 44);
    lv_obj_set_size(osc_trigger_btn_source[OSC_TRIGGER_SOURCE_CH1], 52, BTN_H);
    lv_obj_clear_flag(osc_trigger_btn_source[OSC_TRIGGER_SOURCE_CH1], LV_OBJ_FLAG_HIDDEN);

    osc_trigger_btn_slope[OSC_TRIGGER_SLOPE_RISING] = create_button(container, s_slope_text[OSC_TRIGGER_SLOPE_RISING], 68, 44, 52, BTN_H);
    osc_trigger_btn_slope[OSC_TRIGGER_SLOPE_FALLING] = create_button(container, "Fall", 0, 0, 1, 1);
    lv_obj_add_flag(osc_trigger_btn_slope[OSC_TRIGGER_SLOPE_FALLING], LV_OBJ_FLAG_HIDDEN);

    osc_trigger_value_level = create_value_label(container, 66, 10, 58);
    lv_label_set_text(osc_trigger_value_level, "Level");

    osc_trigger_btn_level_dec = create_button(container, "-", 0, 0, STEP_W, STEP_W);
    osc_trigger_btn_level_inc = create_button(container, "+", 0, 0, STEP_W, STEP_W);
    lv_obj_add_flag(osc_trigger_btn_level_dec, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_trigger_btn_level_inc, LV_OBJ_FLAG_HIDDEN);

    view_osc_trigger_toolbar_update(container);
    return container;
}

void view_osc_trigger_toolbar_update(lv_obj_t *container)
{
    (void)container;

    osc_state_t s;
    char level_text[24];
    ui_channel_t trigger_ch;
    osc_data_snapshot(&s);
    trigger_ch = trigger_source_channel(&s);

    osc_trigger_mode_t mode = s.trigger_mode;
    osc_trigger_slope_t slope = s.trigger_slope;
    if (mode >= OSC_TRIGGER_MODE_COUNT) mode = OSC_TRIGGER_MODE_AUTO;
    if (slope >= OSC_TRIGGER_SLOPE_COUNT) slope = OSC_TRIGGER_SLOPE_RISING;

    for (int i = 0; i < OSC_TRIGGER_MODE_COUNT; i++) {
        if (!osc_trigger_btn_mode[i]) continue;
        bool selected = i == mode;
        lv_obj_t *label = lv_obj_get_child(osc_trigger_btn_mode[i], 0);
        if (i == OSC_TRIGGER_MODE_AUTO) {
            lv_label_set_text(label, mode == OSC_TRIGGER_MODE_NORMAL ? "Norm" : "Auto");
        }
        lv_obj_set_style_bg_color(osc_trigger_btn_mode[i], lv_color_hex(selected ? 0x424252 : 0x2B2B36), 0);
        lv_obj_set_style_border_color(osc_trigger_btn_mode[i], lv_color_hex(selected ? UI_BTN_COLOR_WHITE : 0x555563), 0);
        lv_obj_set_style_text_color(label, lv_color_hex(selected ? UI_BTN_COLOR_WHITE : 0xE8E8F0), 0);
    }
    for (int i = 0; i < OSC_TRIGGER_SLOPE_COUNT; i++) {
        if (!osc_trigger_btn_slope[i]) continue;
        bool selected = (i == slope) || (i == OSC_TRIGGER_SLOPE_RISING);
        lv_obj_t *label = lv_obj_get_child(osc_trigger_btn_slope[i], 0);
        if (i == OSC_TRIGGER_SLOPE_RISING) {
            lv_label_set_text(label, s_slope_text[slope]);
        }
        lv_obj_set_style_bg_color(osc_trigger_btn_slope[i], lv_color_hex(selected ? 0x424252 : 0x2B2B36), 0);
        lv_obj_set_style_border_color(osc_trigger_btn_slope[i], lv_color_hex(selected ? UI_BTN_COLOR_WHITE : 0x555563), 0);
        lv_obj_set_style_text_color(label, lv_color_hex(selected ? UI_BTN_COLOR_WHITE : 0xE8E8F0), 0);
    }
    for (int i = 0; i < OSC_TRIGGER_SOURCE_COUNT; i++) {
        if (!osc_trigger_btn_source[i]) continue;
        if (i == OSC_TRIGGER_SOURCE_CH1) {
            lv_obj_t *label = lv_obj_get_child(osc_trigger_btn_source[i], 0);
            lv_label_set_text(label, s_source_text[s.trigger_source]);
        }
    }

    lv_label_set_text(s_status_value, s.is_running ? "RUN" : "STOP");
    lv_obj_set_style_text_color(s_status_value, lv_color_hex(s.is_running ? UI_BTN_COLOR_RUN : UI_BTN_COLOR_STOP), 0);
    snprintf(level_text, sizeof(level_text), "%+.3fV", s.trigger_level[trigger_ch]);
    lv_label_set_text(osc_trigger_value_level, level_text);
}
