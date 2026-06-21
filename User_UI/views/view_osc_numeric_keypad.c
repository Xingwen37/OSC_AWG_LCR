#include "view_osc_numeric_keypad.h"

#include "common/ui_conf.h"
#include "core/ui_module.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define KEYPAD_W 315
#define KEYPAD_H 222
#define UNIT_AREA_X 158
#define UNIT_AREA_W 140
#define KEY_ROW_Y 64
#define KEY_ROW_STEP 36
#define INPUT_MAX 16

typedef struct {
    const char *text;
    float factor;
} unit_option_t;

static const unit_option_t s_voltage_units[] = {
    {"mV", 0.001f},
    {"V",  1.0f},
};

static const unit_option_t s_time_units[] = {
    {"us", 0.000001f},
    {"ms", 0.001f},
    {"s",  1.0f},
};

static lv_obj_t *s_root;
static lv_obj_t *s_title;
static lv_obj_t *s_input;
static lv_obj_t *s_unit_btns[3];
static lv_obj_t *s_unit_labels[3];

static osc_numeric_kind_t s_kind;
static osc_numeric_apply_cb_t s_apply_cb;
static char s_input_text[INPUT_MAX];
static uint8_t s_unit_count;
static uint8_t s_unit_index;

static const unit_option_t *active_units(void)
{
    return s_kind == OSC_NUMERIC_KIND_VOLTAGE ? s_voltage_units : s_time_units;
}

static uint8_t active_unit_count(void)
{
    return s_kind == OSC_NUMERIC_KIND_VOLTAGE ? 2u : 3u;
}

static void refresh_input(void)
{
    lv_label_set_text(s_input, s_input_text[0] ? s_input_text : "0");
}

static void refresh_units(void)
{
    const unit_option_t *units = active_units();

    for (uint8_t i = 0; i < 3; i++) {
        if (i < s_unit_count) {
            int32_t gap = 2;
            int32_t width = (UNIT_AREA_W - gap * (s_unit_count - 1)) / s_unit_count;
            lv_obj_set_pos(s_unit_btns[i], UNIT_AREA_X + i * (width + gap), 24);
            lv_obj_set_size(s_unit_btns[i], width, 34);
            lv_obj_clear_flag(s_unit_btns[i], LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_unit_labels[i], units[i].text);
            lv_obj_set_style_border_color(s_unit_btns[i],
                                          lv_color_hex(i == s_unit_index ? UI_BTN_COLOR_WHITE : UI_COLOR_BTN_DIM),
                                          0);
            lv_obj_set_style_text_color(s_unit_labels[i],
                                        lv_color_hex(i == s_unit_index ? UI_BTN_COLOR_WHITE : 0xA8A8B8),
                                        0);
        } else {
            lv_obj_add_flag(s_unit_btns[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static lv_obj_t *create_button(lv_obj_t *parent, const char *text, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COLOR_BTN_DIM), 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_set_style_radius(btn, 3, 0);
    lv_obj_set_style_shadow_opa(btn, LV_OPA_TRANSP, 0);
    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(UI_BTN_COLOR_WHITE), 0);
    lv_obj_center(label);
    return btn;
}

static void append_char(char c)
{
    size_t len = strlen(s_input_text);
    if (len >= INPUT_MAX - 1) return;
    if (c == '.' && strchr(s_input_text, '.') != NULL) return;
    s_input_text[len] = c;
    s_input_text[len + 1] = '\0';
    refresh_input();
}

static void toggle_sign(void)
{
    if (s_input_text[0] == '-') {
        memmove(s_input_text, s_input_text + 1, strlen(s_input_text));
    } else {
        size_t len = strlen(s_input_text);
        if (len >= INPUT_MAX - 1) return;
        memmove(s_input_text + 1, s_input_text, len + 1);
        s_input_text[0] = '-';
    }
    refresh_input();
}

static void backspace(void)
{
    size_t len = strlen(s_input_text);
    if (len > 0) s_input_text[len - 1] = '\0';
    refresh_input();
}

static void close_keypad(void)
{
    lv_obj_add_flag(s_root, LV_OBJ_FLAG_HIDDEN);
}

static bool parse_input(float *out)
{
    char *end = NULL;
    if (s_input_text[0] == '\0' || strcmp(s_input_text, "-") == 0 || strcmp(s_input_text, ".") == 0) {
        return false;
    }

    float value = strtof(s_input_text, &end);
    if (end == s_input_text || *end != '\0') return false;

    *out = value * active_units()[s_unit_index].factor;
    return true;
}

static void digit_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    append_char((char)(uintptr_t)lv_event_get_user_data(e));
}

static void action_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    const char *action = (const char *)lv_event_get_user_data(e);

    if (strcmp(action, "sign") == 0) {
        toggle_sign();
    } else if (strcmp(action, "back") == 0) {
        backspace();
    } else if (strcmp(action, "cancel") == 0) {
        close_keypad();
    } else if (strcmp(action, "ok") == 0) {
        float value = 0.0f;
        if (parse_input(&value) && s_apply_cb) {
            s_apply_cb(value);
            close_keypad();
        }
    }
}

static void unit_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    uint8_t index = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    if (index >= s_unit_count) return;
    s_unit_index = index;
    refresh_units();
}

static void set_initial_value(float value)
{
    const unit_option_t *units = active_units();
    float scaled = value / units[s_unit_index].factor;

    if (scaled > -1.0f && scaled < 1.0f && scaled != 0.0f) {
        snprintf(s_input_text, sizeof(s_input_text), "%.3f", scaled);
    } else if (scaled > -10.0f && scaled < 10.0f) {
        snprintf(s_input_text, sizeof(s_input_text), "%.2f", scaled);
    } else {
        snprintf(s_input_text, sizeof(s_input_text), "%.0f", scaled);
    }
}

void osc_numeric_keypad_open(const char *title,
                             osc_numeric_kind_t kind,
                             float current_value,
                             osc_numeric_apply_cb_t apply_cb)
{
    s_kind = kind;
    s_apply_cb = apply_cb;
    s_unit_count = active_unit_count();

    float abs_value = current_value < 0.0f ? -current_value : current_value;
    if (kind == OSC_NUMERIC_KIND_VOLTAGE) {
        s_unit_index = abs_value < 1.0f ? 0u : 1u;
    } else {
        s_unit_index = abs_value < 0.001f ? 0u : (abs_value < 1.0f ? 1u : 2u);
    }

    lv_label_set_text(s_title, title);
    set_initial_value(current_value);
    refresh_input();
    refresh_units();

    lv_obj_move_foreground(s_root);
    lv_obj_clear_flag(s_root, LV_OBJ_FLAG_HIDDEN);
}

static void view_osc_numeric_keypad_init(lv_obj_t *screen)
{
    s_root = lv_obj_create(screen);
    lv_obj_set_size(s_root, KEYPAD_W, KEYPAD_H);
    lv_obj_align(s_root, LV_ALIGN_BOTTOM_LEFT, 5, -5);
    lv_obj_set_style_bg_color(s_root, lv_color_hex(UI_COLOR_BG_PANEL), 0);
    lv_obj_set_style_bg_opa(s_root, 240, 0);
    lv_obj_set_style_border_width(s_root, 2, 0);
    lv_obj_set_style_border_color(s_root, lv_color_hex(UI_COLOR_BTN_DIM), 0);
    lv_obj_set_style_radius(s_root, 8, 0);
    lv_obj_set_style_pad_all(s_root, 4, 0);
    lv_obj_remove_flag(s_root, LV_OBJ_FLAG_SCROLLABLE);

    s_title = lv_label_create(s_root);
    lv_label_set_text(s_title, "Input");
    lv_obj_set_style_text_color(s_title, lv_color_hex(0xA8A8B8), 0);
    lv_obj_set_pos(s_title, 6, 4);

    s_input = lv_label_create(s_root);
    lv_obj_set_size(s_input, 146, 34);
    lv_obj_set_pos(s_input, 6, 24);
    lv_obj_set_style_text_color(s_input, lv_color_hex(UI_BTN_COLOR_WHITE), 0);
    lv_obj_set_style_text_font(s_input, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_align(s_input, LV_TEXT_ALIGN_LEFT, 0);

    for (uint8_t i = 0; i < 3; i++) {
        s_unit_btns[i] = create_button(s_root, "", UNIT_AREA_X + i * 47, 24, 45, 34);
        s_unit_labels[i] = lv_obj_get_child(s_unit_btns[i], 0);
        lv_obj_add_event_cb(s_unit_btns[i], unit_event_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
    }

    static const char *keys[12] = {"7", "8", "9", "4", "5", "6", "1", "2", "3", "+/-", "0", "."};
    for (int i = 0; i < 12; i++) {
        int row = i / 3;
        int col = i % 3;
        lv_obj_t *btn = create_button(s_root, keys[i], 6 + col * 58,
                                      KEY_ROW_Y + row * KEY_ROW_STEP, 54, 32);
        if (strcmp(keys[i], "+/-") == 0) {
            lv_obj_add_event_cb(btn, action_event_cb, LV_EVENT_CLICKED, "sign");
        } else {
            lv_obj_add_event_cb(btn, digit_event_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)keys[i][0]);
        }
    }

    lv_obj_t *back = create_button(s_root, "DEL", 182, KEY_ROW_Y, 116, 32);
    lv_obj_t *cancel = create_button(s_root, "Cancel", 182, KEY_ROW_Y + KEY_ROW_STEP, 116, 32);
    lv_obj_t *ok = create_button(s_root, "OK", 182, KEY_ROW_Y + KEY_ROW_STEP * 2, 116, 68);

    lv_obj_add_event_cb(back, action_event_cb, LV_EVENT_CLICKED, "back");
    lv_obj_add_event_cb(cancel, action_event_cb, LV_EVENT_CLICKED, "cancel");
    lv_obj_add_event_cb(ok, action_event_cb, LV_EVENT_CLICKED, "ok");

    lv_obj_set_style_border_color(back, lv_color_hex(UI_BTN_COLOR_WAIT), 0);
    lv_obj_set_style_border_color(cancel, lv_color_hex(UI_BTN_COLOR_WHITE_DIM), 0);
    lv_obj_set_style_border_color(ok, lv_color_hex(UI_BTN_COLOR_RUN), 0);
    lv_obj_set_style_bg_color(ok, lv_color_hex(0x20452B), 0);
    lv_obj_add_flag(s_root, LV_OBJ_FLAG_HIDDEN);
}

UI_MODULE_REGISTER(osc_numeric_keypad) = {
    .name = "osc_numeric_keypad",
    .init = view_osc_numeric_keypad_init,
    .update = NULL,
    .event_init = NULL,
    .update_period_ms = 0,
};
