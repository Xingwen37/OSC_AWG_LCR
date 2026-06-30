#include "views/view_awg_toolbar.h"

#include "core/ui_module.h"
#include "data/awg_data.h"
#include "models/model_awg_toolbar.h"
#include "presenters/presenter_awg_toolbar.h"
#include <stdio.h>

#define AWG_TOOLBAR_X 595
#define AWG_TOOLBAR_Y 2
#define AWG_TOOLBAR_W 200
#define AWG_TOOLBAR_H 418

lv_obj_t *view_awg_toolbar;
lv_obj_t *awg_toolbar_wave_btns[AWG_WAVE_COUNT];
lv_obj_t *awg_toolbar_channel_btns[UI_CH_COUNT];
lv_obj_t *awg_toolbar_digit_btns[10];
lv_obj_t *awg_toolbar_sign_btn;
lv_obj_t *awg_toolbar_decimal_btn;
lv_obj_t *awg_toolbar_unit_btn;
lv_obj_t *awg_toolbar_delete_btn;
lv_obj_t *awg_toolbar_cancel_btn;
lv_obj_t *awg_toolbar_enter_btn;

static lv_obj_t *s_feature_btns[5];
static lv_obj_t *s_keypad_frame;
static lv_obj_t *s_selected_label;
static lv_obj_t *s_unit_arrow_label;

static uint32_t awg_channel_color(ui_channel_t ch)
{
    return ch == UI_CH_2 ? UI_AWG_COLOR_CH2 : UI_AWG_COLOR_CH1;
}

static uint32_t awg_channel_dim_color(ui_channel_t ch)
{
    return ch == UI_CH_2 ? UI_AWG_COLOR_CH2_DIM : UI_AWG_COLOR_CH1_DIM;
}

static lv_obj_t *button_label(lv_obj_t *btn)
{
    return lv_obj_get_child(btn, 0);
}

static void style_dropdown_list(lv_obj_t *dropdown);

static void dropdown_open_event_cb(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_CLICKED || code == LV_EVENT_VALUE_CHANGED) {
        lv_obj_t *dropdown = lv_event_get_target(event);
        style_dropdown_list(dropdown);
    }
}

static void style_panel(lv_obj_t *obj, uint32_t bg, uint32_t border, int32_t radius)
{
    lv_obj_set_style_bg_color(obj, lv_color_hex(bg), 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_border_color(obj, lv_color_hex(border), 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_shadow_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

static lv_obj_t *create_button(lv_obj_t *parent, const char *text,
                               int32_t x, int32_t y, int32_t w, int32_t h,
                               uint32_t bg, uint32_t border, int32_t radius)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_pos(btn, x, y);
    style_panel(btn, bg, border, radius);
    lv_obj_set_style_pad_all(btn, 0, 0);

    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(label, w - 4);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xF0F2F4), 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
    lv_obj_center(label);
    return btn;
}

static lv_obj_t *create_dropdown(lv_obj_t *parent, const char *options,
                                 int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *dropdown = lv_dropdown_create(parent);
    lv_obj_set_size(dropdown, w, h);
    lv_obj_set_pos(dropdown, x, y);
    lv_dropdown_set_options(dropdown, options);
    lv_obj_set_style_bg_color(dropdown, lv_color_hex(0x222A31), 0);
    lv_obj_set_style_border_width(dropdown, 1, 0);
    lv_obj_set_style_border_color(dropdown, lv_color_hex(0x53616A), 0);
    lv_obj_set_style_radius(dropdown, 4, 0);
    lv_obj_set_style_pad_top(dropdown, 7, 0);
    lv_obj_set_style_pad_bottom(dropdown, 0, 0);
    lv_obj_set_style_pad_left(dropdown, 4, 0);
    lv_obj_set_style_pad_right(dropdown, 10, 0);
    lv_obj_set_style_text_color(dropdown, lv_color_hex(0xC8D4DA), 0);
    lv_obj_set_style_text_font(dropdown, &lv_font_montserrat_12, 0);
    lv_obj_set_style_shadow_opa(dropdown, LV_OPA_TRANSP, 0);
    lv_dropdown_set_symbol(dropdown, NULL);
    lv_obj_set_style_bg_opa(dropdown, LV_OPA_TRANSP, LV_PART_INDICATOR);
    lv_obj_remove_flag(dropdown, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(dropdown, dropdown_open_event_cb, LV_EVENT_ALL, NULL);
    return dropdown;
}

static void style_dropdown_list(lv_obj_t *dropdown)
{
    lv_obj_t *list = lv_dropdown_get_list(dropdown);
    if (!list) return;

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

static lv_obj_t *create_group(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *group = lv_obj_create(parent);
    lv_obj_set_size(group, w, h);
    lv_obj_set_pos(group, x, y);
    style_panel(group, 0x22252A, 0x50616A, 4);
    return group;
}

static void create_wave_buttons(lv_obj_t *parent)
{
    lv_obj_t *group = create_group(parent, 6, 8, 188, 90);

    awg_toolbar_wave_btns[AWG_WAVE_SINE] =
        create_button(group, "Sine", 8, 10, 52, 30, 0x171A1F, 0x4B545A, 5);
    awg_toolbar_wave_btns[AWG_WAVE_SQUARE] =
        create_button(group, "Square", 66, 10, 58, 30, 0x171A1F, 0x4B545A, 5);
    awg_toolbar_wave_btns[AWG_WAVE_TRIANGLE] =
        create_button(group, "Ramp", 130, 10, 50, 30, 0x171A1F, 0x4B545A, 5);
    awg_toolbar_wave_btns[AWG_WAVE_PULSE] =
        create_button(group, "Pulse", 28, 50, 58, 30, 0x171A1F, 0x4B545A, 5);
    awg_toolbar_wave_btns[AWG_WAVE_NOISE] =
        create_button(group, "Noise", 104, 50, 58, 30, 0x171A1F, 0x4B545A, 5);
}

static void create_numeric_keypad(lv_obj_t *parent)
{
    lv_obj_t *group = create_group(parent, 6, 112, 188, 186);

    s_keypad_frame = lv_obj_create(group);
    lv_obj_set_size(s_keypad_frame, 174, 156);
    lv_obj_set_pos(s_keypad_frame, 7, 22);
    lv_obj_set_style_bg_color(s_keypad_frame, lv_color_hex(0x171A1F), 0);
    lv_obj_set_style_border_width(s_keypad_frame, 1, 0);
    lv_obj_set_style_border_color(s_keypad_frame, lv_color_hex(0x3B454C), 0);
    lv_obj_set_style_radius(s_keypad_frame, 4, 0);
    lv_obj_set_style_pad_all(s_keypad_frame, 0, 0);
    lv_obj_remove_flag(s_keypad_frame, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *title = lv_label_create(group);
    lv_label_set_text(title, "Numeric Input");
    lv_obj_set_pos(title, 8, 5);
    lv_obj_set_width(title, 172);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xAEB7BD), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_12, 0);

    static const char *keys[4][3] = {
        {"7", "8", "9"},
        {"4", "5", "6"},
        {"1", "2", "3"},
        {"+/-", "0", "."},
    };

    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 3; col++) {
            const char *text = keys[row][col];
            lv_obj_t *btn = create_button(group, text,
                                          12 + col * 42,
                                          30 + row * 36,
                                          36, 30,
                                          0x202329, 0x333941, 4);
            if (text[0] >= '0' && text[0] <= '9' && text[1] == '\0') {
                awg_toolbar_digit_btns[text[0] - '0'] = btn;
            } else if (text[0] == '+' && text[1] == '/') {
                awg_toolbar_sign_btn = btn;
            } else if (text[0] == '.') {
                awg_toolbar_decimal_btn = btn;
            }
        }
    }

    awg_toolbar_unit_btn = create_dropdown(group, "Unit", 134, 30, 44, 30);
    s_unit_arrow_label = lv_label_create(group);
    lv_label_set_text(s_unit_arrow_label, LV_SYMBOL_DOWN);
    lv_obj_set_pos(s_unit_arrow_label, 168, 39);
    lv_obj_set_width(s_unit_arrow_label, 8);
    lv_obj_set_style_text_align(s_unit_arrow_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(s_unit_arrow_label, lv_color_hex(0xB8C2C8), 0);
    lv_obj_set_style_text_font(s_unit_arrow_label, &lv_font_montserrat_12, 0);
    lv_obj_remove_flag(s_unit_arrow_label,
                       LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    awg_toolbar_delete_btn = create_button(group, "Del", 134, 66, 44, 30,
                                           0x222A31, 0x53616A, 4);
    awg_toolbar_cancel_btn = create_button(group, "Cancel", 134, 102, 44, 30,
                                           0x222A31, 0x53616A, 4);
    awg_toolbar_enter_btn = create_button(group, "Enter", 134, 138, 44, 30,
                                          0x222A31, 0x53616A, 4);
    lv_obj_set_style_text_color(button_label(awg_toolbar_cancel_btn),
                                lv_color_hex(0xF0B4B4), 0);
    lv_obj_set_style_text_color(button_label(awg_toolbar_enter_btn),
                                lv_color_hex(UI_BTN_COLOR_RUN), 0);
}

static void create_feature_buttons(lv_obj_t *parent)
{
    static const char *labels[] = {"Mod", "Sweep", "Burst", "Utility", "Default"};
    static const int16_t x[] = {8, 72, 136, 40, 104};
    static const int16_t y[] = {306, 306, 306, 334, 334};
    static const int16_t w[] = {56, 56, 56, 58, 66};

    for (uint32_t i = 0; i < 5; i++) {
        s_feature_btns[i] = create_button(parent, labels[i], x[i], y[i], w[i], 24,
                                          0x202329, 0x4B545A, 4);
    }
}

static void create_channel_buttons(lv_obj_t *parent)
{
    lv_obj_t *group = create_group(parent, 6, 362, 188, 50);

    awg_toolbar_channel_btns[UI_CH_1] =
        create_button(group, "AWG1", 8, 6, 82, 38, 0x171A1F, UI_AWG_COLOR_CH1_DIM, 4);
    awg_toolbar_channel_btns[UI_CH_2] =
        create_button(group, "AWG2", 98, 6, 82, 38, 0x171A1F, UI_AWG_COLOR_CH2_DIM, 4);
}

void view_awg_toolbar_init(lv_obj_t *screen)
{
    view_awg_toolbar = lv_obj_create(screen);
    lv_obj_set_size(view_awg_toolbar, AWG_TOOLBAR_W, AWG_TOOLBAR_H);
    lv_obj_set_pos(view_awg_toolbar, AWG_TOOLBAR_X, AWG_TOOLBAR_Y);
    style_panel(view_awg_toolbar, 0x17191D, 0x3F4B52, 4);

    create_wave_buttons(view_awg_toolbar);
    create_numeric_keypad(view_awg_toolbar);
    create_feature_buttons(view_awg_toolbar);
    create_channel_buttons(view_awg_toolbar);

    s_selected_label = lv_label_create(view_awg_toolbar);
    lv_obj_set_pos(s_selected_label, 10, 99);
    lv_obj_set_width(s_selected_label, 180);
    lv_label_set_long_mode(s_selected_label, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(s_selected_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(s_selected_label, &lv_font_montserrat_12, 0);

    view_awg_toolbar_update();
    view_awg_toolbar_set_visible(model_awg_toolbar_get_visible());
}

void view_awg_toolbar_set_visible(bool visible)
{
    if (visible) {
        lv_obj_clear_flag(view_awg_toolbar, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(view_awg_toolbar, LV_OBJ_FLAG_HIDDEN);
    }
}

void view_awg_toolbar_set_numeric_input(const char *field, const char *value, bool active)
{
    (void)field;
    (void)value;
    (void)active;
    if (!view_awg_toolbar || !s_selected_label || !s_keypad_frame) return;
    lv_obj_set_style_border_width(s_keypad_frame, 1, 0);
    view_awg_toolbar_update();
}

void view_awg_toolbar_update(void)
{
    if (!view_awg_toolbar) return;
    if (!s_selected_label || !s_keypad_frame || !awg_toolbar_unit_btn) return;

    awg_state_t state;
    awg_data_snapshot(&state);
    ui_channel_t selected = state.selected_channel;
    if (selected >= UI_CH_COUNT) selected = UI_CH_1;

    uint32_t selected_color = awg_channel_color(selected);
    uint32_t selected_dim = awg_channel_dim_color(selected);
    awg_wave_type_t wave = state.wave_type[selected];

    char title[32];
    snprintf(title, sizeof(title), "AWG%d  %s",
             selected == UI_CH_2 ? 2 : 1,
             wave < AWG_WAVE_COUNT ? AWG_WAVE_META[wave].name : "Off");
    lv_label_set_text(s_selected_label, title);
    lv_obj_set_style_text_color(s_selected_label, lv_color_hex(selected_color), 0);

    lv_obj_set_style_border_color(view_awg_toolbar, lv_color_hex(selected_dim), 0);
    lv_obj_set_style_border_color(s_keypad_frame, lv_color_hex(selected_color), 0);
    lv_obj_set_style_border_color(awg_toolbar_unit_btn, lv_color_hex(selected_color), 0);
    lv_obj_set_style_text_color(awg_toolbar_unit_btn, lv_color_hex(selected_color), 0);
    if (s_unit_arrow_label) {
        lv_obj_set_style_text_color(s_unit_arrow_label, lv_color_hex(0xB8C2C8), 0);
    }

    for (int i = 0; i < AWG_WAVE_COUNT; i++) {
        bool active = wave == AWG_WAVE_META[i].wave_type;
        lv_obj_t *btn = awg_toolbar_wave_btns[i];
        if (!btn) continue;
        lv_obj_t *label = button_label(btn);
        if (!label) continue;
        lv_obj_set_style_bg_color(btn, lv_color_hex(active ? 0x30333A : 0x171A1F), 0);
        lv_obj_set_style_border_color(btn, lv_color_hex(active ? selected_color : 0x4B545A), 0);
        lv_obj_set_style_text_color(label, lv_color_hex(active ? selected_color : 0xF0F2F4), 0);
    }

    for (int ch = 0; ch < UI_CH_COUNT; ch++) {
        bool active_ch = selected == ch;
        uint32_t color = awg_channel_color((ui_channel_t)ch);
        uint32_t dim = awg_channel_dim_color((ui_channel_t)ch);
        if (!awg_toolbar_channel_btns[ch]) continue;
        lv_obj_t *ch_label = button_label(awg_toolbar_channel_btns[ch]);
        if (!ch_label) continue;

        lv_obj_set_style_bg_color(awg_toolbar_channel_btns[ch],
                                  lv_color_hex(active_ch ? 0x30333A : 0x171A1F), 0);
        lv_obj_set_style_border_color(awg_toolbar_channel_btns[ch],
                                      lv_color_hex(active_ch ? color : dim), 0);
        lv_obj_set_style_text_color(ch_label,
                                    lv_color_hex(active_ch ? color : dim), 0);
    }
}

static void awg_toolbar_init_cb(lv_obj_t *screen)
{
    awg_data_init_once();
    model_awg_toolbar_init();
    view_awg_toolbar_init(screen);
}

static void awg_toolbar_update_cb(void)
{
    static uint32_t s_last_version = 0;
    static bool s_last_visible = false;
    uint32_t version = awg_data_get_version();
    bool visible = model_awg_toolbar_get_visible();

    if (version == s_last_version && visible == s_last_visible) return;
    s_last_version = version;
    s_last_visible = visible;

    view_awg_toolbar_set_visible(visible);
    if (visible) view_awg_toolbar_update();
}

UI_MODULE_REGISTER(awg_toolbar) = {
    .name = "awg_toolbar",
    .init = awg_toolbar_init_cb,
    .update = awg_toolbar_update_cb,
    .event_init = event_init_awg_toolbar,
    .update_period_ms = 33,
};
