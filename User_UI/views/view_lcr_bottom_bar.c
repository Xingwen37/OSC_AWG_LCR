#include "views/view_lcr_bottom_bar.h"

#include "common/ui_units.h"
#include "core/ui_module.h"
#include "data/lcr_data.h"
#include "models/model_lcr_bottom_bar.h"
#include "models/model_awg_toolbar.h"
#include "models/model_osc_toolbar.h"
#include "presenters/presenter_awg_config_modal.h"
#include "presenters/presenter_osc_channel_dialog.h"
#include "presenters/presenter_osc_channel_measure_dialog.h"
#include "views/view_awg_toolbar.h"
#include "views/view_lcr_panel.h"
#include "views/view_lcr_toolbar.h"
#include "views/view_osc_toolbar.h"
#include <stdio.h>

lv_obj_t *view_lcr_bottom_bar;
static lv_obj_t *lcr_title_label;
static lv_obj_t *lcr_mode_label;

static void lcr_format_freq(char *buf, size_t len, float hz)
{
    if (hz >= 1000000.0f) {
        snprintf(buf, len, "%.3gMHz", hz / 1000000.0f);
    } else if (hz >= 1000.0f) {
        snprintf(buf, len, "%.3gkHz", hz / 1000.0f);
    } else {
        snprintf(buf, len, "%.3gHz", hz);
    }
}

static lv_obj_t *view_lcr_bottom_bar_create(lv_obj_t *parent, uint32_t color, uint32_t color_dim, int32_t x, int32_t y)
{
    lv_obj_t *cont = lv_obj_create(parent);
    lv_obj_set_size(cont, 150, 52);
    lv_obj_set_pos(cont, x, y);
    lv_obj_set_style_bg_color(cont, lv_color_hex(UI_COLOR_BG_PANEL), LV_PART_MAIN);
    lv_obj_set_style_radius(cont, 5, LV_PART_MAIN);
    lv_obj_set_style_border_width(cont, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(cont, lv_color_hex(color_dim), LV_PART_MAIN);
    lv_obj_set_style_pad_all(cont, 5, LV_PART_MAIN);
    lv_obj_add_flag(cont, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(cont, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *accent = lv_obj_create(cont);
    lv_obj_set_size(accent, 4, 42);
    lv_obj_align(accent, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_color(accent, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_border_width(accent, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(accent, 2, LV_PART_MAIN);
    lv_obj_remove_flag(accent, LV_OBJ_FLAG_SCROLLABLE);

    lcr_title_label = lv_label_create(cont);
    lv_obj_set_pos(lcr_title_label, 10, 1);
    lv_obj_set_width(lcr_title_label, 126);
    lv_obj_set_style_text_color(lcr_title_label, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(lcr_title_label, &font_montserrat_14, 0);
    lv_label_set_text(lcr_title_label, "LCR");

    lcr_mode_label = lv_label_create(cont);
    lv_obj_set_pos(lcr_mode_label, 10, 25);
    lv_obj_set_width(lcr_mode_label, 126);
    lv_obj_set_style_text_color(lcr_mode_label, lv_color_hex(0x9EA0B8), 0);
    lv_obj_set_style_text_font(lcr_mode_label, &font_montserrat_14, 0);
    lv_label_set_long_mode(lcr_mode_label, LV_LABEL_LONG_CLIP);

    return cont;
}

void view_lcr_bottom_bar_init(lv_obj_t *screen)
{
    view_lcr_bottom_bar = view_lcr_bottom_bar_create(screen, UI_LCR_COLOR_CH1, UI_LCR_COLOR_CH1_DIM, 625, 423);
}

void view_lcr_bottom_bar_update(void)
{
    static uint32_t s_last_seen_version = 0;
    uint32_t v = lcr_data_get_version();
    if (v == s_last_seen_version) return;
    s_last_seen_version = v;

    lcr_state_t s;
    char freq[16];
    char text[48];

    lcr_data_snapshot(&s);
    lcr_format_freq(freq, sizeof(freq), s.test_freq_hz);
    snprintf(text, sizeof(text), "%s %s %s %s %s",
             LCR_PRIMARY_META[s.primary].symbol,
             freq,
             LCR_EQ_META[s.equiv],
             s.condition_mode == LCR_COND_AUTO ? "CA" : "CM",
             LCR_RANGE_META[s.range_mode]);
    lv_label_set_text(lcr_mode_label, text);
    lv_obj_set_style_border_color(view_lcr_bottom_bar,
                                  lv_color_hex(s.is_enabled ? UI_LCR_COLOR_CH1 : UI_LCR_COLOR_CH1_DIM),
                                  0);
    lv_obj_set_style_text_color(lcr_title_label,
                                lv_color_hex(s.is_enabled ? UI_LCR_COLOR_CH1 : UI_LCR_COLOR_CH1_DIM),
                                0);
}

static void lcr_bottom_bar_init_cb(lv_obj_t *screen)
{
    lcr_data_init_once();
    model_lcr_bottom_bar_init();
    view_lcr_bottom_bar_init(screen);
    view_lcr_bottom_bar_update();
}

static void lcr_bottom_bar_update_cb(void)
{
    model_lcr_bottom_bar_update();
    view_lcr_bottom_bar_update();
}

static void lcr_bottom_bar_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    presenter_awg_config_modal_close();
    presenter_osc_channel_dialog_close();
    presenter_osc_channel_measure_dialog_close();
    model_awg_toolbar_set_visible(false);
    model_osc_toolbar_set_visible(false);
    if (view_awg_toolbar && lv_obj_is_valid(view_awg_toolbar)) {
        view_awg_toolbar_set_visible(false);
    }
    view_osc_toolbar_set_visible(false);
    view_lcr_panel_set_visible(true);
    view_lcr_toolbar_set_visible(true);
}

static void lcr_bottom_bar_event_init_cb(void)
{
    lv_obj_add_event_cb(view_lcr_bottom_bar, lcr_bottom_bar_event_cb, LV_EVENT_CLICKED, NULL);
}

UI_MODULE_REGISTER(lcr_bottom_bar) = {
    .name = "lcr_bottom_bar",
    .init = lcr_bottom_bar_init_cb,
    .update = lcr_bottom_bar_update_cb,
    .event_init = lcr_bottom_bar_event_init_cb,
    .update_period_ms = 100,
};
