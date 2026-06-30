#include "views/view_lcr_panel.h"

#include "common/ui_units.h"
#include "core/ui_module.h"
#include "data/lcr_data.h"
#include "views/view_measure_result_strip.h"
#include <stdio.h>

#define LCR_RESULT_COUNT 6

static uint32_t s_last_seen_version;
static bool s_result_visible[LCR_RESULT_COUNT] = {true, true, true, true, true, true};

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

void view_lcr_panel_init(lv_obj_t *screen)
{
    (void)screen;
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
    if (v == s_last_seen_version) return;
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

UI_MODULE_REGISTER(lcr_panel) = {
    .name = "lcr_panel",
    .init = lcr_panel_init_cb,
    .update = lcr_panel_update_cb,
    .event_init = NULL,
    .update_period_ms = 100,
};
