#include "views/view_lcr_toolbar.h"

#include "bridge/ui_backend_cmd.h"
#include "core/ui_module.h"
#include "data/lcr_data.h"
#include "views/view_lcr_panel.h"
#include "views/view_osc_wave_display.h"
#include <stdio.h>
#include <stdint.h>

#define LCR_TOOLBAR_X 595
#define LCR_TOOLBAR_Y 2
#define LCR_TOOLBAR_W 200
#define LCR_TOOLBAR_H 418

typedef enum {
    LCR_TOOL_MODE = 0,
    LCR_TOOL_FREQ,
    LCR_TOOL_LEVEL,
    LCR_TOOL_EQUIV,
    LCR_TOOL_COND,
    LCR_TOOL_RANGE,
    LCR_TOOL_RUN,
    LCR_TOOL_SPEED,
    LCR_TOOL_TRIG,
    LCR_TOOL_OPEN,
    LCR_TOOL_SHORT,
    LCR_TOOL_DISPLAY,
    LCR_TOOL_DEFAULT,
    LCR_TOOL_COUNT
} lcr_tool_t;

lv_obj_t *view_lcr_toolbar;

static lv_obj_t *s_value_labels[LCR_TOOL_COUNT];
static lv_obj_t *s_mode_btns[LCR_PRIMARY_COUNT];
static lv_obj_t *s_run_btn;
static lv_obj_t *s_utility_btns[6];
static lv_obj_t *s_result_btns[6];
static uint32_t s_last_seen_version;

static const float LCR_FREQ_STEPS[] = {100.0f, 120.0f, 1000.0f, 10000.0f, 100000.0f};
static const float LCR_LEVEL_STEPS[] = {0.1f, 0.3f, 1.0f, 2.0f};

static void lcr_format_freq(char *buf, size_t len, float hz)
{
    if (hz >= 1000000.0f) snprintf(buf, len, "%.3g MHz", hz / 1000000.0f);
    else if (hz >= 1000.0f) snprintf(buf, len, "%.3g kHz", hz / 1000.0f);
    else snprintf(buf, len, "%.3g Hz", hz);
}

static int lcr_find_float_step(const float *steps, int count, float value)
{
    for (int i = 0; i < count; i++) {
        if (steps[i] == value) return i;
    }
    return 0;
}

static void style_panel(lv_obj_t *obj, uint32_t bg, uint32_t border, int32_t radius)
{
    lv_obj_set_style_bg_color(obj, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_border_color(obj, lv_color_hex(border), 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_shadow_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

static lv_obj_t *button_label(lv_obj_t *btn)
{
    return lv_obj_get_child(btn, 0);
}

static lv_obj_t *create_button(lv_obj_t *parent, const char *text,
                               int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_size(btn, w, h);
    style_panel(btn, 0x171A1F, 0x4B545A, 4);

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

static lv_obj_t *create_group(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *group = lv_obj_create(parent);
    lv_obj_set_pos(group, x, y);
    lv_obj_set_size(group, w, h);
    style_panel(group, 0x22252A, 0x50616A, 4);
    return group;
}

static lv_obj_t *create_tool_row(lv_obj_t *parent, const char *name,
                                 int32_t y, lcr_tool_t tool)
{
    lv_obj_t *btn = create_button(parent, "", 8, y, 172, 34);
    lv_obj_t *name_label = lv_label_create(btn);
    lv_label_set_text(name_label, name);
    lv_obj_set_pos(name_label, 8, 10);
    lv_obj_set_width(name_label, 54);
    lv_obj_set_style_text_color(name_label, lv_color_hex(0xAEB7BD), 0);
    lv_obj_set_style_text_font(name_label, &lv_font_montserrat_12, 0);

    s_value_labels[tool] = lv_label_create(btn);
    lv_label_set_text(s_value_labels[tool], "--");
    lv_obj_set_pos(s_value_labels[tool], 62, 9);
    lv_obj_set_width(s_value_labels[tool], 98);
    lv_obj_set_style_text_align(s_value_labels[tool], LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_text_color(s_value_labels[tool], lv_color_hex(0xF0F2F4), 0);
    lv_obj_set_style_text_font(s_value_labels[tool], &font_montserrat_14, 0);
    return btn;
}

static void tool_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;

    lcr_tool_t tool = (lcr_tool_t)(uintptr_t)lv_event_get_user_data(event);
    lcr_state_t s;
    lcr_data_snapshot(&s);

    switch (tool) {
    case LCR_TOOL_MODE: {
        lcr_primary_t primary = (lcr_primary_t)((s.primary + 1) % LCR_PRIMARY_COUNT);
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_LCR, UI_BACKEND_CMD_LCR_SET_PRIMARY,
                                    UI_CH_NONE, 0, 0.0f, (int32_t)primary, (uint32_t)primary);
        lcr_data_set_primary(primary);
        break;
    }
    case LCR_TOOL_FREQ: {
        int idx = lcr_find_float_step(LCR_FREQ_STEPS, (int)(sizeof(LCR_FREQ_STEPS) / sizeof(LCR_FREQ_STEPS[0])), s.test_freq_hz);
        idx = (idx + 1) % (int)(sizeof(LCR_FREQ_STEPS) / sizeof(LCR_FREQ_STEPS[0]));
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_LCR, UI_BACKEND_CMD_LCR_SET_TEST_FREQ,
                                    UI_CH_NONE, 0, LCR_FREQ_STEPS[idx], 0, 0);
        lcr_data_set_test_freq(LCR_FREQ_STEPS[idx]);
        break;
    }
    case LCR_TOOL_LEVEL: {
        int idx = lcr_find_float_step(LCR_LEVEL_STEPS, (int)(sizeof(LCR_LEVEL_STEPS) / sizeof(LCR_LEVEL_STEPS[0])), s.test_level_vrms);
        idx = (idx + 1) % (int)(sizeof(LCR_LEVEL_STEPS) / sizeof(LCR_LEVEL_STEPS[0]));
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_LCR, UI_BACKEND_CMD_LCR_SET_TEST_LEVEL,
                                    UI_CH_NONE, 0, LCR_LEVEL_STEPS[idx], 0, 0);
        lcr_data_set_test_level(LCR_LEVEL_STEPS[idx]);
        break;
    }
    case LCR_TOOL_EQUIV: {
        lcr_equiv_t equiv = (lcr_equiv_t)((s.equiv + 1) % LCR_EQ_COUNT);
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_LCR, UI_BACKEND_CMD_LCR_SET_EQUIV,
                                    UI_CH_NONE, 0, 0.0f, (int32_t)equiv, (uint32_t)equiv);
        lcr_data_set_equiv(equiv);
        break;
    }
    case LCR_TOOL_COND: {
        lcr_condition_mode_t mode = (lcr_condition_mode_t)((s.condition_mode + 1) % LCR_COND_COUNT);
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_LCR, UI_BACKEND_CMD_LCR_SET_CONDITION_MODE,
                                    UI_CH_NONE, 0, 0.0f, (int32_t)mode, (uint32_t)mode);
        lcr_data_set_condition_mode(mode);
        break;
    }
    case LCR_TOOL_RANGE: {
        lcr_range_mode_t mode = (lcr_range_mode_t)((s.range_mode + 1) % LCR_RANGE_COUNT);
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_LCR, UI_BACKEND_CMD_LCR_SET_RANGE_MODE,
                                    UI_CH_NONE, 0, 0.0f, (int32_t)mode, (uint32_t)mode);
        lcr_data_set_range_mode(mode);
        break;
    }
    case LCR_TOOL_RUN: {
        bool enabled = !s.is_enabled;
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_LCR, UI_BACKEND_CMD_LCR_SET_ENABLED,
                                    UI_CH_NONE, 0, enabled ? 1.0f : 0.0f,
                                    enabled ? 1 : 0, enabled ? 1U : 0U);
        lcr_data_set_enabled(enabled);
        break;
    }
    case LCR_TOOL_DEFAULT:
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_LCR, UI_BACKEND_CMD_LCR_DEFAULT,
                                    UI_CH_NONE, 0, 0.0f, 0, 0);
        lcr_data_set_primary(LCR_PRIMARY_C);
        lcr_data_set_test_freq(1000.0f);
        lcr_data_set_test_level(1.0f);
        lcr_data_set_equiv(LCR_EQ_SERIES);
        lcr_data_set_condition_mode(LCR_COND_AUTO);
        lcr_data_set_range_mode(LCR_RANGE_AUTO);
        lcr_data_set_enabled(true);
        break;
    case LCR_TOOL_OPEN:
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_LCR, UI_BACKEND_CMD_LCR_OPEN_CAL,
                                    UI_CH_NONE, 0, 0.0f, 0, 0);
        break;
    case LCR_TOOL_SHORT:
        ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_LCR, UI_BACKEND_CMD_LCR_SHORT_CAL,
                                    UI_CH_NONE, 0, 0.0f, 0, 0);
        break;
    case LCR_TOOL_SPEED:
    case LCR_TOOL_TRIG:
    case LCR_TOOL_DISPLAY:
    default:
        break;
    }

    s_last_seen_version = 0;
    view_lcr_toolbar_update();
    view_lcr_panel_update();
}

static void mode_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;

    lcr_primary_t primary = (lcr_primary_t)(uintptr_t)lv_event_get_user_data(event);
    if (primary >= LCR_PRIMARY_COUNT) return;
    ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_LCR, UI_BACKEND_CMD_LCR_SET_PRIMARY,
                                UI_CH_NONE, 0, 0.0f, (int32_t)primary, (uint32_t)primary);
    lcr_data_set_primary(primary);
    s_last_seen_version = 0;
    view_lcr_toolbar_update();
    view_lcr_panel_update();
}

static void result_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;

    uint8_t index = (uint8_t)(uintptr_t)lv_event_get_user_data(event);
    view_lcr_panel_toggle_result(index);
    s_last_seen_version = UINT32_MAX;
    view_lcr_toolbar_update();
    view_osc_wave_display_sync_layout();
}

void view_lcr_toolbar_init(lv_obj_t *screen)
{
    view_lcr_toolbar = lv_obj_create(screen);
    lv_obj_set_pos(view_lcr_toolbar, LCR_TOOLBAR_X, LCR_TOOLBAR_Y);
    lv_obj_set_size(view_lcr_toolbar, LCR_TOOLBAR_W, LCR_TOOLBAR_H);
    style_panel(view_lcr_toolbar, 0x17191D, 0x3F4B52, 4);

    lv_obj_t *mode_group = create_group(view_lcr_toolbar, 6, 8, 188, 188);
    s_mode_btns[LCR_PRIMARY_L] = create_button(mode_group, "L", 8, 8, 39, 28);
    s_mode_btns[LCR_PRIMARY_C] = create_button(mode_group, "C", 52, 8, 39, 28);
    s_mode_btns[LCR_PRIMARY_R] = create_button(mode_group, "R", 96, 8, 39, 28);
    s_mode_btns[LCR_PRIMARY_Z] = create_button(mode_group, "Z", 140, 8, 40, 28);
    create_tool_row(mode_group, "FREQ", 42, LCR_TOOL_FREQ);
    create_tool_row(mode_group, "LEVEL", 78, LCR_TOOL_LEVEL);
    create_tool_row(mode_group, "EQUIV", 114, LCR_TOOL_EQUIV);
    create_tool_row(mode_group, "COND", 150, LCR_TOOL_COND);

    lv_obj_t *range_group = create_group(view_lcr_toolbar, 6, 202, 188, 78);
    create_tool_row(range_group, "RANGE", 8, LCR_TOOL_RANGE);
    s_run_btn = create_tool_row(range_group, "STATE", 42, LCR_TOOL_RUN);

    lv_obj_t *result_group = create_group(view_lcr_toolbar, 6, 286, 188, 58);
    s_result_btns[0] = create_button(result_group, "Main", 8, 4, 52, 24);
    s_result_btns[1] = create_button(result_group, "Q", 68, 4, 52, 24);
    s_result_btns[2] = create_button(result_group, "D", 128, 4, 52, 24);
    s_result_btns[3] = create_button(result_group, "ESR", 8, 30, 52, 24);
    s_result_btns[4] = create_button(result_group, "Z", 68, 30, 52, 24);
    s_result_btns[5] = create_button(result_group, "theta", 128, 30, 52, 24);

    lv_obj_t *utility_group = create_group(view_lcr_toolbar, 6, 352, 188, 58);
    s_utility_btns[0] = create_button(utility_group, "Speed", 8, 4, 52, 24);
    s_utility_btns[1] = create_button(utility_group, "Trig", 68, 4, 52, 24);
    s_utility_btns[2] = create_button(utility_group, "Disp", 128, 4, 52, 24);
    s_utility_btns[3] = create_button(utility_group, "Open", 8, 30, 52, 24);
    s_utility_btns[4] = create_button(utility_group, "Short", 68, 30, 52, 24);
    s_utility_btns[5] = create_button(utility_group, "Dflt", 128, 30, 52, 24);

    for (int i = 0; i < LCR_PRIMARY_COUNT; i++) {
        lv_obj_add_event_cb(s_mode_btns[i], mode_event_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
    }
    for (int i = LCR_TOOL_FREQ; i < LCR_TOOL_SPEED; i++) {
        lv_obj_t *btn = lv_obj_get_parent(s_value_labels[i]);
        lv_obj_add_event_cb(btn, tool_event_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
    }
    lv_obj_add_event_cb(s_utility_btns[0], tool_event_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)LCR_TOOL_SPEED);
    lv_obj_add_event_cb(s_utility_btns[1], tool_event_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)LCR_TOOL_TRIG);
    lv_obj_add_event_cb(s_utility_btns[2], tool_event_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)LCR_TOOL_DISPLAY);
    lv_obj_add_event_cb(s_utility_btns[3], tool_event_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)LCR_TOOL_OPEN);
    lv_obj_add_event_cb(s_utility_btns[4], tool_event_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)LCR_TOOL_SHORT);
    lv_obj_add_event_cb(s_utility_btns[5], tool_event_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)LCR_TOOL_DEFAULT);
    for (int i = 0; i < 6; i++) {
        lv_obj_add_event_cb(s_result_btns[i], result_event_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
    }

    view_lcr_toolbar_update();
    view_lcr_toolbar_set_visible(false);
}

void view_lcr_toolbar_set_visible(bool visible)
{
    if (!view_lcr_toolbar || !lv_obj_is_valid(view_lcr_toolbar)) return;
    if (visible) {
        lv_obj_remove_flag(view_lcr_toolbar, LV_OBJ_FLAG_HIDDEN);
        s_last_seen_version = 0;
        view_lcr_toolbar_update();
    } else {
        lv_obj_add_flag(view_lcr_toolbar, LV_OBJ_FLAG_HIDDEN);
    }
}

void view_lcr_toolbar_update(void)
{
    if (!view_lcr_toolbar || !lv_obj_is_valid(view_lcr_toolbar)) return;
    for (int i = LCR_TOOL_FREQ; i < LCR_TOOL_SPEED; i++) {
        if (!s_value_labels[i] || !lv_obj_is_valid(s_value_labels[i])) return;
    }
    for (int i = 0; i < LCR_PRIMARY_COUNT; i++) {
        if (!s_mode_btns[i] || !lv_obj_is_valid(s_mode_btns[i])) return;
    }

    uint32_t v = lcr_data_get_version();
    if (v == s_last_seen_version) return;
    s_last_seen_version = v;

    lcr_state_t s;
    char freq[24];
    char level[24];

    lcr_data_snapshot(&s);
    lcr_format_freq(freq, sizeof(freq), s.test_freq_hz);
    snprintf(level, sizeof(level), "%.3g Vrms", s.test_level_vrms);

    lv_label_set_text(s_value_labels[LCR_TOOL_FREQ], freq);
    lv_label_set_text(s_value_labels[LCR_TOOL_LEVEL], level);
    lv_label_set_text(s_value_labels[LCR_TOOL_EQUIV], LCR_EQ_META[s.equiv]);
    lv_label_set_text(s_value_labels[LCR_TOOL_COND], LCR_COND_META[s.condition_mode]);
    lv_label_set_text(s_value_labels[LCR_TOOL_RANGE], LCR_RANGE_META[s.range_mode]);
    lv_label_set_text(s_value_labels[LCR_TOOL_RUN], s.is_enabled ? "RUN" : "HOLD");

    lv_obj_set_style_border_color(view_lcr_toolbar, lv_color_hex(UI_LCR_COLOR_CH1_DIM), 0);
    for (int i = 0; i < LCR_PRIMARY_COUNT; i++) {
        bool active = s.primary == (lcr_primary_t)i;
        lv_obj_set_style_border_color(s_mode_btns[i],
                                      lv_color_hex(active ? UI_LCR_COLOR_CH1 : 0x4B545A),
                                      0);
        lv_obj_set_style_bg_color(s_mode_btns[i],
                                  lv_color_hex(active ? 0x203028 : 0x171A1F),
                                  0);
        lv_obj_set_style_text_color(button_label(s_mode_btns[i]),
                                    lv_color_hex(active ? UI_LCR_COLOR_CH1 : 0xF0F2F4),
                                    0);
    }
    lv_obj_set_style_border_color(s_run_btn,
                                  lv_color_hex(s.is_enabled ? UI_BTN_COLOR_RUN : UI_BTN_COLOR_WAIT),
                                  0);
    lv_obj_set_style_text_color(s_value_labels[LCR_TOOL_RUN],
                                lv_color_hex(s.is_enabled ? UI_BTN_COLOR_RUN : UI_BTN_COLOR_WAIT),
                                0);
    for (int i = 0; i < 6; i++) {
        if (!s_utility_btns[i] || !lv_obj_is_valid(s_utility_btns[i])) continue;
        lv_obj_set_style_border_color(s_utility_btns[i], lv_color_hex(0x4B545A), 0);
        lv_obj_set_style_text_color(button_label(s_utility_btns[i]), lv_color_hex(0xF0F2F4), 0);
    }
    lv_obj_set_style_border_color(s_utility_btns[5], lv_color_hex(UI_LCR_COLOR_CH1_DIM), 0);
    for (int i = 0; i < 6; i++) {
        if (!s_result_btns[i] || !lv_obj_is_valid(s_result_btns[i])) continue;
        bool active = view_lcr_panel_result_visible((uint8_t)i);
        lv_obj_set_style_border_color(s_result_btns[i],
                                      lv_color_hex(active ? UI_LCR_COLOR_CH1 : 0x4B545A),
                                      0);
        lv_obj_set_style_bg_color(s_result_btns[i],
                                  lv_color_hex(active ? 0x203028 : 0x171A1F),
                                  0);
        lv_obj_set_style_text_color(button_label(s_result_btns[i]),
                                    lv_color_hex(active ? UI_LCR_COLOR_CH1 : 0xF0F2F4),
                                    0);
    }
}

static void lcr_toolbar_init_cb(lv_obj_t *screen)
{
    lcr_data_init_once();
    view_lcr_toolbar_init(screen);
}

static void lcr_toolbar_update_cb(void)
{
    view_lcr_toolbar_update();
}

UI_MODULE_REGISTER(lcr_toolbar) = {
    .name = "lcr_toolbar",
    .init = lcr_toolbar_init_cb,
    .update = lcr_toolbar_update_cb,
    .event_init = NULL,
    .update_period_ms = 100,
};
