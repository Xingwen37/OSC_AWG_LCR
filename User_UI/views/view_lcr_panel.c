#include "views/view_lcr_panel.h"

#include "common/ui_units.h"
#include "core/ui_module.h"
#include "data/lcr_data.h"
#include "views/view_measure_result_strip.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LCR_RESULT_COUNT 6
#define LCR_INPUT_BUFFER_SIZE 24
#define LCR_INPUT_MAX_SIGNIFICANT_DIGITS 7

static uint32_t s_last_seen_version;
static bool s_result_visible[LCR_RESULT_COUNT] = {true, true, true, true, true, true};
static lv_obj_t *s_keypad_overlay;
static lv_obj_t *s_keypad_title_label;
static lv_obj_t *s_keypad_value_label;
static lv_obj_t *s_keypad_unit_dropdown;
static lv_obj_t *s_keypad_digit_btns[10];
static lv_obj_t *s_keypad_sign_btn;
static lv_obj_t *s_keypad_decimal_btn;
static lv_obj_t *s_keypad_delete_btn;
static lv_obj_t *s_keypad_cancel_btn;
static lv_obj_t *s_keypad_enter_btn;
static lcr_custom_target_t s_input_target = LCR_CUSTOM_COUNT;
static ui_meas_type_t s_input_measure_type = UI_MEAS_TYPE_PCT;
static char s_input_buffer[LCR_INPUT_BUFFER_SIZE];
static bool s_replace_on_digit;

typedef enum {
    LCR_INPUT_UNIT_NONE = 0,
    LCR_INPUT_UNIT_PF,
    LCR_INPUT_UNIT_NF,
    LCR_INPUT_UNIT_UF,
    LCR_INPUT_UNIT_MF,
    LCR_INPUT_UNIT_F,
    LCR_INPUT_UNIT_UH,
    LCR_INPUT_UNIT_MH,
    LCR_INPUT_UNIT_H,
    LCR_INPUT_UNIT_OHM,
    LCR_INPUT_UNIT_KOHM,
    LCR_INPUT_UNIT_MOHM,
    LCR_INPUT_UNIT_DEG
} lcr_input_unit_t;

static lcr_input_unit_t s_input_unit = LCR_INPUT_UNIT_NONE;

static void lcr_format_engineering(char *buf, size_t len, float value,
                                   int base_idx, const char *unit, int sig_figs)
{
    static const char * const prefixes[] = {"p", "n", "u", "m", "", "k", "M", "G"};
    int idx = base_idx;
    float scaled = value;
    float abs_val = scaled < 0.0f ? -scaled : scaled;

    while (abs_val >= 1000.0f && idx < UI_UNIT_GIGA) {
        scaled /= 1000.0f;
        abs_val /= 1000.0f;
        idx++;
    }
    while (abs_val < 1.0f && abs_val > 0.0f && idx > UI_UNIT_PICO) {
        scaled *= 1000.0f;
        abs_val *= 1000.0f;
        idx--;
    }

    int decimals = 3;
    if (abs_val >= 100.0f) decimals = sig_figs > 3 ? sig_figs - 3 : 0;
    else if (abs_val >= 10.0f) decimals = sig_figs > 2 ? sig_figs - 2 : 0;
    else if (abs_val >= 1.0f) decimals = sig_figs > 1 ? sig_figs - 1 : 0;

    snprintf(buf, len, "%.*f %s%s", decimals, scaled, prefixes[idx], unit);
}

static void lcr_format_value(char *buf, size_t len, ui_meas_type_t type,
                             float value, int sig_figs)
{
    switch (type) {
    case UI_MEAS_TYPE_CAP:
        lcr_format_engineering(buf, len, value, UI_UNIT_BASE_CAP, "F", sig_figs);
        break;
    case UI_MEAS_TYPE_IND:
        lcr_format_engineering(buf, len, value, UI_UNIT_BASE_IND, "H", sig_figs);
        break;
    case UI_MEAS_TYPE_RES:
        lcr_format_engineering(buf, len, value, UI_UNIT_BASE_RES, "Ohm", sig_figs);
        break;
    default:
        snprintf(buf, len, "%.4g", value);
        break;
    }
}

static float lcr_abs_float(float value)
{
    return value < 0.0f ? -value : value;
}

static const char *lcr_input_target_name(lcr_custom_target_t target)
{
    switch (target) {
    case LCR_CUSTOM_PRIMARY: return "Primary";
    case LCR_CUSTOM_Q: return "Q";
    case LCR_CUSTOM_D: return "D";
    case LCR_CUSTOM_ESR: return "ESR";
    case LCR_CUSTOM_Z: return "Z";
    case LCR_CUSTOM_THETA: return "theta";
    default: return "";
    }
}

static bool lcr_input_allows_negative(void)
{
    return s_input_target == LCR_CUSTOM_THETA;
}

static float lcr_input_unit_multiplier(void)
{
    switch (s_input_unit) {
    case LCR_INPUT_UNIT_PF: return 0.001f;
    case LCR_INPUT_UNIT_UF: return 1000.0f;
    case LCR_INPUT_UNIT_MF: return 1000000.0f;
    case LCR_INPUT_UNIT_F: return 1000000000.0f;
    case LCR_INPUT_UNIT_UH: return 0.001f;
    case LCR_INPUT_UNIT_H: return 1000.0f;
    case LCR_INPUT_UNIT_KOHM: return 1000.0f;
    case LCR_INPUT_UNIT_MOHM: return 1000000.0f;
    default: return 1.0f;
    }
}

static const char *lcr_input_unit_label(void)
{
    switch (s_input_unit) {
    case LCR_INPUT_UNIT_PF: return "pF";
    case LCR_INPUT_UNIT_NF: return "nF";
    case LCR_INPUT_UNIT_UF: return "uF";
    case LCR_INPUT_UNIT_MF: return "mF";
    case LCR_INPUT_UNIT_F: return "F";
    case LCR_INPUT_UNIT_UH: return "uH";
    case LCR_INPUT_UNIT_MH: return "mH";
    case LCR_INPUT_UNIT_H: return "H";
    case LCR_INPUT_UNIT_OHM: return "Ohm";
    case LCR_INPUT_UNIT_KOHM: return "kOhm";
    case LCR_INPUT_UNIT_MOHM: return "MOhm";
    case LCR_INPUT_UNIT_DEG: return "deg";
    default: return "";
    }
}

static void lcr_input_set_unit_options(void)
{
    if (!s_keypad_unit_dropdown) return;

    switch (s_input_measure_type) {
    case UI_MEAS_TYPE_CAP:
        lv_dropdown_set_options(s_keypad_unit_dropdown, "pF\nnF\nuF\nmF\nF");
        switch (s_input_unit) {
        case LCR_INPUT_UNIT_NF: lv_dropdown_set_selected(s_keypad_unit_dropdown, 1); break;
        case LCR_INPUT_UNIT_UF: lv_dropdown_set_selected(s_keypad_unit_dropdown, 2); break;
        case LCR_INPUT_UNIT_MF: lv_dropdown_set_selected(s_keypad_unit_dropdown, 3); break;
        case LCR_INPUT_UNIT_F: lv_dropdown_set_selected(s_keypad_unit_dropdown, 4); break;
        default: lv_dropdown_set_selected(s_keypad_unit_dropdown, 0); break;
        }
        break;
    case UI_MEAS_TYPE_IND:
        lv_dropdown_set_options(s_keypad_unit_dropdown, "uH\nmH\nH");
        if (s_input_unit == LCR_INPUT_UNIT_MH) lv_dropdown_set_selected(s_keypad_unit_dropdown, 1);
        else if (s_input_unit == LCR_INPUT_UNIT_H) lv_dropdown_set_selected(s_keypad_unit_dropdown, 2);
        else lv_dropdown_set_selected(s_keypad_unit_dropdown, 0);
        break;
    case UI_MEAS_TYPE_RES:
        lv_dropdown_set_options(s_keypad_unit_dropdown, "Ohm\nkOhm\nMOhm");
        if (s_input_unit == LCR_INPUT_UNIT_KOHM) lv_dropdown_set_selected(s_keypad_unit_dropdown, 1);
        else if (s_input_unit == LCR_INPUT_UNIT_MOHM) lv_dropdown_set_selected(s_keypad_unit_dropdown, 2);
        else lv_dropdown_set_selected(s_keypad_unit_dropdown, 0);
        break;
    case UI_MEAS_TYPE_ANGLE:
        lv_dropdown_set_options(s_keypad_unit_dropdown, "deg");
        lv_dropdown_set_selected(s_keypad_unit_dropdown, 0);
        break;
    default:
        lv_dropdown_set_options(s_keypad_unit_dropdown, "-");
        lv_dropdown_set_selected(s_keypad_unit_dropdown, 0);
        break;
    }
}

static void lcr_input_prepare_unit(ui_meas_type_t measure_type, float value)
{
    float magnitude = lcr_abs_float(value);
    s_input_measure_type = measure_type;

    switch (measure_type) {
    case UI_MEAS_TYPE_CAP:
        if (magnitude >= 1000000000.0f) s_input_unit = LCR_INPUT_UNIT_F;
        else if (magnitude >= 1000000.0f) s_input_unit = LCR_INPUT_UNIT_MF;
        else if (magnitude >= 1000.0f) s_input_unit = LCR_INPUT_UNIT_UF;
        else if (magnitude >= 1.0f) s_input_unit = LCR_INPUT_UNIT_NF;
        else s_input_unit = LCR_INPUT_UNIT_PF;
        break;
    case UI_MEAS_TYPE_IND:
        if (magnitude >= 1000.0f) s_input_unit = LCR_INPUT_UNIT_H;
        else if (magnitude >= 1.0f) s_input_unit = LCR_INPUT_UNIT_MH;
        else s_input_unit = LCR_INPUT_UNIT_UH;
        break;
    case UI_MEAS_TYPE_RES:
        if (magnitude >= 1000000.0f) s_input_unit = LCR_INPUT_UNIT_MOHM;
        else if (magnitude >= 1000.0f) s_input_unit = LCR_INPUT_UNIT_KOHM;
        else s_input_unit = LCR_INPUT_UNIT_OHM;
        break;
    case UI_MEAS_TYPE_ANGLE:
        s_input_unit = LCR_INPUT_UNIT_DEG;
        break;
    default:
        s_input_unit = LCR_INPUT_UNIT_NONE;
        break;
    }
}

static int lcr_significant_digits(const char *text)
{
    int count = 0;
    bool nonzero = false;
    bool any = false;

    for (const char *p = text; *p; p++) {
        if (*p < '0' || *p > '9') continue;
        any = true;
        if (*p != '0') nonzero = true;
        if (nonzero) count++;
    }
    return count > 0 ? count : (any ? 1 : 0);
}

static void lcr_input_refresh(void)
{
    if (!s_keypad_value_label) return;
    lv_label_set_text_fmt(s_keypad_value_label, "%s %s",
                          s_input_buffer[0] ? s_input_buffer : "0",
                          lcr_input_unit_label());
}

static void lcr_input_append_char(char value)
{
    if (s_input_target >= LCR_CUSTOM_COUNT) return;
    if (s_replace_on_digit) {
        s_input_buffer[0] = '\0';
        s_replace_on_digit = false;
    }

    size_t length = strlen(s_input_buffer);
    if (length >= sizeof(s_input_buffer) - 1) return;

    char candidate[LCR_INPUT_BUFFER_SIZE];
    memcpy(candidate, s_input_buffer, length);
    candidate[length] = value;
    candidate[length + 1] = '\0';
    if (lcr_significant_digits(candidate) > LCR_INPUT_MAX_SIGNIFICANT_DIGITS) return;

    s_input_buffer[length] = value;
    s_input_buffer[length + 1] = '\0';
    lcr_input_refresh();
}

static lv_obj_t *lcr_keypad_button(lv_obj_t *parent, const char *text,
                                   int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_pos(button, x, y);
    lv_obj_set_size(button, w, h);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x202329), 0);
    lv_obj_set_style_border_width(button, 1, 0);
    lv_obj_set_style_border_color(button, lv_color_hex(0x3B454C), 0);
    lv_obj_set_style_radius(button, 4, 0);
    lv_obj_set_style_shadow_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(button, 0, 0);
    lv_obj_remove_flag(button, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xF0F2F4), 0);
    lv_obj_center(label);
    return button;
}

static void lcr_keypad_close(void)
{
    s_input_target = LCR_CUSTOM_COUNT;
    s_input_buffer[0] = '\0';
    if (s_keypad_overlay) lv_obj_add_flag(s_keypad_overlay, LV_OBJ_FLAG_HIDDEN);
}

static void lcr_keypad_digit_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    int digit = (int)(uintptr_t)lv_event_get_user_data(event);
    if (digit < 0 || digit > 9) return;
    lcr_input_append_char((char)('0' + digit));
}

static void lcr_keypad_decimal_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_input_target >= LCR_CUSTOM_COUNT) return;

    if (s_replace_on_digit) {
        snprintf(s_input_buffer, sizeof(s_input_buffer), "0.");
        s_replace_on_digit = false;
        lcr_input_refresh();
    } else if (!strchr(s_input_buffer, '.')) {
        lcr_input_append_char('.');
    }
}

static void lcr_keypad_sign_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_input_target >= LCR_CUSTOM_COUNT || !lcr_input_allows_negative()) return;

    size_t length = strlen(s_input_buffer);
    if (s_input_buffer[0] == '-') {
        memmove(s_input_buffer, s_input_buffer + 1, length);
    } else if (length < sizeof(s_input_buffer) - 1) {
        memmove(s_input_buffer + 1, s_input_buffer, length + 1);
        s_input_buffer[0] = '-';
    }
    s_replace_on_digit = false;
    lcr_input_refresh();
}

static void lcr_keypad_delete_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_input_target >= LCR_CUSTOM_COUNT) return;

    if (s_replace_on_digit) {
        s_input_buffer[0] = '\0';
        s_replace_on_digit = false;
    } else {
        size_t length = strlen(s_input_buffer);
        if (length > 0) s_input_buffer[length - 1] = '\0';
    }
    lcr_input_refresh();
}

static void lcr_keypad_unit_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_VALUE_CHANGED) return;

    uint16_t selected = lv_dropdown_get_selected(s_keypad_unit_dropdown);
    switch (s_input_measure_type) {
    case UI_MEAS_TYPE_CAP:
        s_input_unit = (lcr_input_unit_t)(LCR_INPUT_UNIT_PF + selected);
        break;
    case UI_MEAS_TYPE_IND:
        s_input_unit = (lcr_input_unit_t)(LCR_INPUT_UNIT_UH + selected);
        break;
    case UI_MEAS_TYPE_RES:
        s_input_unit = (lcr_input_unit_t)(LCR_INPUT_UNIT_OHM + selected);
        break;
    case UI_MEAS_TYPE_ANGLE:
        s_input_unit = LCR_INPUT_UNIT_DEG;
        break;
    default:
        s_input_unit = LCR_INPUT_UNIT_NONE;
        break;
    }
    lcr_input_refresh();
}

static void lcr_keypad_enter_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_input_target >= LCR_CUSTOM_COUNT || !s_input_buffer[0] ||
        strcmp(s_input_buffer, "-") == 0) return;

    char *end = NULL;
    float value = strtof(s_input_buffer, &end);
    if (end == s_input_buffer || *end != '\0' || value != value) return;
    if (!lcr_input_allows_negative() && value < 0.0f) return;

    value *= lcr_input_unit_multiplier();
    lcr_data_set_custom_measurement(s_input_target, value);
    s_last_seen_version = 0;
    view_lcr_panel_update();
    lcr_keypad_close();
}

static void lcr_keypad_cancel_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED) lcr_keypad_close();
}

static void lcr_keypad_create(lv_obj_t *screen)
{
    if (!screen || s_keypad_overlay) return;

    s_keypad_overlay = lv_obj_create(screen);
    lv_obj_set_pos(s_keypad_overlay, 216, 54);
    lv_obj_set_size(s_keypad_overlay, 368, 286);
    lv_obj_set_style_bg_color(s_keypad_overlay, lv_color_hex(0x141A1E), 0);
    lv_obj_set_style_bg_opa(s_keypad_overlay, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_keypad_overlay, 1, 0);
    lv_obj_set_style_border_color(s_keypad_overlay, lv_color_hex(UI_LCR_COLOR_CH1), 0);
    lv_obj_set_style_radius(s_keypad_overlay, 6, 0);
    lv_obj_set_style_pad_all(s_keypad_overlay, 0, 0);
    lv_obj_set_style_shadow_opa(s_keypad_overlay, LV_OPA_TRANSP, 0);
    lv_obj_remove_flag(s_keypad_overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_keypad_overlay, LV_OBJ_FLAG_HIDDEN);

    s_keypad_title_label = lv_label_create(s_keypad_overlay);
    lv_obj_set_pos(s_keypad_title_label, 18, 14);
    lv_obj_set_width(s_keypad_title_label, 332);
    lv_obj_set_style_text_font(s_keypad_title_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_keypad_title_label, lv_color_hex(UI_LCR_COLOR_CH1), 0);
    lv_label_set_text(s_keypad_title_label, "LCR Custom Value");

    s_keypad_value_label = lv_label_create(s_keypad_overlay);
    lv_obj_set_pos(s_keypad_value_label, 18, 42);
    lv_obj_set_width(s_keypad_value_label, 210);
    lv_obj_set_style_text_font(s_keypad_value_label, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(s_keypad_value_label, lv_color_hex(0xF0F6F8), 0);
    lv_label_set_long_mode(s_keypad_value_label, LV_LABEL_LONG_CLIP);

    s_keypad_unit_dropdown = lv_dropdown_create(s_keypad_overlay);
    lv_obj_set_pos(s_keypad_unit_dropdown, 236, 36);
    lv_obj_set_size(s_keypad_unit_dropdown, 112, 34);
    lv_obj_set_style_bg_color(s_keypad_unit_dropdown, lv_color_hex(0x202A30), 0);
    lv_obj_set_style_border_width(s_keypad_unit_dropdown, 1, 0);
    lv_obj_set_style_border_color(s_keypad_unit_dropdown, lv_color_hex(0x53616A), 0);
    lv_obj_set_style_radius(s_keypad_unit_dropdown, 4, 0);
    lv_obj_set_style_text_font(s_keypad_unit_dropdown, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_keypad_unit_dropdown, lv_color_hex(0xF0F6F8), 0);
    lv_obj_add_event_cb(s_keypad_unit_dropdown, lcr_keypad_unit_event_cb,
                        LV_EVENT_VALUE_CHANGED, NULL);

    static const char *keys[4][3] = {
        {"7", "8", "9"},
        {"4", "5", "6"},
        {"1", "2", "3"},
        {"+/-", "0", "."},
    };

    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 3; col++) {
            const char *text = keys[row][col];
            lv_obj_t *button = lcr_keypad_button(s_keypad_overlay, text,
                                                 18 + col * 58,
                                                 86 + row * 44,
                                                 48, 36);
            if (text[0] >= '0' && text[0] <= '9' && text[1] == '\0') {
                int digit = text[0] - '0';
                s_keypad_digit_btns[digit] = button;
                lv_obj_add_event_cb(button, lcr_keypad_digit_event_cb,
                                    LV_EVENT_CLICKED, (void *)(uintptr_t)digit);
            } else if (text[0] == '+' && text[1] == '/') {
                s_keypad_sign_btn = button;
                lv_obj_add_event_cb(button, lcr_keypad_sign_event_cb,
                                    LV_EVENT_CLICKED, NULL);
            } else if (text[0] == '.') {
                s_keypad_decimal_btn = button;
                lv_obj_add_event_cb(button, lcr_keypad_decimal_event_cb,
                                    LV_EVENT_CLICKED, NULL);
            }
        }
    }

    s_keypad_delete_btn = lcr_keypad_button(s_keypad_overlay, "Del", 216, 86, 132, 36);
    s_keypad_cancel_btn = lcr_keypad_button(s_keypad_overlay, "Cancel", 216, 138, 132, 36);
    s_keypad_enter_btn = lcr_keypad_button(s_keypad_overlay, "Enter", 216, 190, 132, 36);
    lv_obj_set_style_text_color(lv_obj_get_child(s_keypad_cancel_btn, 0),
                                lv_color_hex(0xF0B4B4), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(s_keypad_enter_btn, 0),
                                lv_color_hex(UI_BTN_COLOR_RUN), 0);
    lv_obj_add_event_cb(s_keypad_delete_btn, lcr_keypad_delete_event_cb,
                        LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(s_keypad_cancel_btn, lcr_keypad_cancel_event_cb,
                        LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(s_keypad_enter_btn, lcr_keypad_enter_event_cb,
                        LV_EVENT_CLICKED, NULL);
}

static bool lcr_result_index_to_target(uint16_t index,
                                       lcr_custom_target_t *target,
                                       ui_meas_type_t *measure_type,
                                       float *value)
{
    lcr_state_t state;
    lcr_data_snapshot(&state);

    switch (index) {
    case 0:
        *target = LCR_CUSTOM_PRIMARY;
        *measure_type = LCR_PRIMARY_META[state.primary].measure_type;
        *value = state.primary_value;
        return true;
    case 1:
        *target = LCR_CUSTOM_Q;
        *measure_type = UI_MEAS_TYPE_PCT;
        *value = state.q_value;
        return true;
    case 2:
        *target = LCR_CUSTOM_D;
        *measure_type = UI_MEAS_TYPE_PCT;
        *value = state.d_value;
        return true;
    case 3:
        *target = LCR_CUSTOM_ESR;
        *measure_type = UI_MEAS_TYPE_RES;
        *value = state.esr_ohm;
        return true;
    case 4:
        *target = LCR_CUSTOM_Z;
        *measure_type = UI_MEAS_TYPE_RES;
        *value = state.z_ohm;
        return true;
    case 5:
        *target = LCR_CUSTOM_THETA;
        *measure_type = UI_MEAS_TYPE_ANGLE;
        *value = state.theta_deg;
        return true;
    default:
        return false;
    }
}

static void lcr_keypad_open(uint16_t result_index)
{
    if (!s_keypad_overlay) return;

    float value = 0.0f;
    ui_meas_type_t measure_type = UI_MEAS_TYPE_PCT;
    lcr_custom_target_t target = LCR_CUSTOM_COUNT;
    if (!lcr_result_index_to_target(result_index, &target, &measure_type, &value)) return;

    s_input_target = target;
    lcr_input_prepare_unit(measure_type, value);
    lcr_input_set_unit_options();
    snprintf(s_input_buffer, sizeof(s_input_buffer), "%.6g",
             value / lcr_input_unit_multiplier());
    s_replace_on_digit = true;

    lv_label_set_text_fmt(s_keypad_title_label, "Set %s",
                          result_index == 0 ? "L/C/R/Z" : lcr_input_target_name(target));
    lcr_input_refresh();
    lv_obj_clear_flag(s_keypad_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_keypad_overlay);
}

static void lcr_result_card_click_cb(ui_measure_source_t source,
                                     uint16_t source_index,
                                     void *user_data)
{
    (void)user_data;
    if (source != UI_MEASURE_SOURCE_LCR) return;
    lcr_keypad_open(source_index);
}

void view_lcr_panel_init(lv_obj_t *screen)
{
    lcr_keypad_create(screen);
    view_measure_result_strip_set_source_enabled(UI_MEASURE_SOURCE_LCR, false);
    view_lcr_panel_update();
}

void view_lcr_panel_set_visible(bool visible)
{
    if (visible) {
        view_measure_result_strip_set_source_enabled(UI_MEASURE_SOURCE_LCR, true);
        s_last_seen_version = 0;
        view_lcr_panel_update();
    }
}

void view_lcr_panel_toggle_result(uint8_t result_index)
{
    if (result_index >= LCR_RESULT_COUNT) return;
    s_result_visible[result_index] = !s_result_visible[result_index];
    s_last_seen_version = 0;
    view_lcr_panel_update();
}

bool view_lcr_panel_result_visible(uint8_t result_index)
{
    if (result_index >= LCR_RESULT_COUNT) return false;
    return s_result_visible[result_index];
}

void view_lcr_panel_update(void)
{
    uint32_t v = lcr_data_get_version();
    if (v == s_last_seen_version && !lcr_data_has_custom_measurements()) return;
    s_last_seen_version = v;

    lcr_state_t s;
    ui_measure_result_item_t items[LCR_RESULT_COUNT];
    char primary[32];
    char q[24];
    char d[24];
    char esr[32];
    char z[32];
    char theta[32];

    lcr_data_snapshot(&s);
    lcr_format_value(primary, sizeof(primary), LCR_PRIMARY_META[s.primary].measure_type, s.primary_value, 5);
    snprintf(q, sizeof(q), "%.4g", s.q_value);
    snprintf(d, sizeof(d), "%.4g", s.d_value);
    lcr_format_value(esr, sizeof(esr), UI_MEAS_TYPE_RES, s.esr_ohm, 4);
    lcr_format_value(z, sizeof(z), UI_MEAS_TYPE_RES, s.z_ohm, 4);
    snprintf(theta, sizeof(theta), "%.3f deg", s.theta_deg);

    items[0] = (ui_measure_result_item_t){LCR_PRIMARY_META[s.primary].symbol, primary, UI_LCR_COLOR_CH1, s_result_visible[0]};
    items[1] = (ui_measure_result_item_t){"Q", q, UI_LCR_COLOR_CH1, s_result_visible[1]};
    items[2] = (ui_measure_result_item_t){"D", d, UI_LCR_COLOR_CH1, s_result_visible[2]};
    items[3] = (ui_measure_result_item_t){"ESR", esr, UI_LCR_COLOR_CH1, s_result_visible[3]};
    items[4] = (ui_measure_result_item_t){"Z", z, UI_LCR_COLOR_CH1, s_result_visible[4]};
    items[5] = (ui_measure_result_item_t){"theta", theta, UI_LCR_COLOR_CH1, s_result_visible[5]};
    view_measure_result_strip_set_source_items(UI_MEASURE_SOURCE_LCR, items, LCR_RESULT_COUNT);
}

static void lcr_panel_init_cb(lv_obj_t *screen)
{
    lcr_data_init_once();
    view_lcr_panel_init(screen);
}

static void lcr_panel_update_cb(void)
{
    view_lcr_panel_update();
}

static void lcr_panel_event_init_cb(void)
{
    view_measure_result_strip_set_click_cb(lcr_result_card_click_cb, NULL);
}

UI_MODULE_REGISTER(lcr_panel) = {
    .name = "lcr_panel",
    .init = lcr_panel_init_cb,
    .update = lcr_panel_update_cb,
    .event_init = lcr_panel_event_init_cb,
    .update_period_ms = 100,
};
