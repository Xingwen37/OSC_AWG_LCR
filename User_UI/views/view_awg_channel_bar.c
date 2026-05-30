#include "view_awg_channel_bar.h"
#include "view_awg_wave_picker_modal.h"
#include "models/model_awg_channel_bar.h"
#include "presenters/presenter_awg_channel_bar.h"
#include "presenters/presenter_awg_wave_picker_modal.h"
#include "../common/ui_units.h"
#include "core/ui_module.h"
#include "data/awg_data.h"

lv_obj_t *view_awg_channel_bar[2];
static lv_obj_t *signal_labels[2][signal_data_count];

lv_obj_t *view_create_awg_channel_bar(lv_obj_t *parent,lv_obj_t *signal_labels[], uint32_t color,uint32_t color_dim, int32_t x, int32_t y)
{
    //--- 1. 容器：包裹所有组件 ---
    lv_obj_t *cont = lv_obj_create(parent);
    lv_obj_set_style_bg_color(cont, lv_color_hex(UI_COLOR_BG_PANEL), LV_PART_MAIN);

    lv_obj_set_style_radius(cont, 10, LV_PART_MAIN);
    lv_obj_set_size(cont, 150, 110);
    lv_obj_set_style_pad_top(cont, 10, LV_PART_MAIN);

    lv_obj_set_style_border_width(cont, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(cont, lv_color_hex(UI_COLOR_BG_PANEL), LV_PART_MAIN);
    //lv_obj_remove_flag(cont, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_set_pos(cont, x, y);

    lv_obj_set_style_pad_row(cont, 2, 0);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);

    for( int i = 0; i < signal_data_count; i++)
    {

        signal_labels[i] = lv_label_create(cont);

        // 设置默认样式
        // lv_obj_set_width(label, LV_PCT(100));
        lv_obj_set_style_text_color(signal_labels[i], lv_color_hex(color), 0);
    }

    lv_obj_set_style_border_color(cont, lv_color_hex(color_dim), 0);

    return cont;
}

void view_awg_channel_bar_init(lv_obj_t *screen)
{
    view_awg_channel_bar[0] = view_create_awg_channel_bar(screen,signal_labels[0], UI_AWG_COLOR_CH1, UI_AWG_COLOR_CH1_DIM, 315, 365);
    view_awg_channel_bar[1] = view_create_awg_channel_bar(screen,signal_labels[1], UI_AWG_COLOR_CH2, UI_AWG_COLOR_CH2_DIM, 470, 365);
}

void view_update_awg_channel_bar(void)
{
    static uint32_t s_last_seen_version = 0;
    uint32_t v = awg_data_get_version();
    if (v == s_last_seen_version) return;
    s_last_seen_version = v;

    awg_state_t s;
    awg_data_snapshot(&s);
    if (!s.ch_enabled[CHANNEL_1] && !s.ch_enabled[CHANNEL_2]) return;

    if (s.ch_enabled[CHANNEL_1]) {
        lv_obj_set_style_border_color(view_awg_channel_bar[CHANNEL_1], lv_color_hex(UI_AWG_COLOR_CH1), 0);
    }
    if (s.ch_enabled[CHANNEL_2]) {
        lv_obj_set_style_border_color(view_awg_channel_bar[CHANNEL_2], lv_color_hex(UI_AWG_COLOR_CH2), 0);
    }

    for (int i = 0; i < signal_data_count; i++) {
        for (int ch = 0; ch < CHANNEL_COUNT; ch++) {
            if (!s.ch_enabled[ch]) continue;
            lv_label_set_val_auto(signal_labels[ch][i],
                                  AWG_SIGNAL_DATA_META[i].measure_type,
                                  AWG_SIGNAL_DATA_META[i].name,
                                  s.data[ch][i],
                                  4);
        }
    }
}

static void awg_channel_bar_init_cb(lv_obj_t *screen)
{
    awg_data_init_once();
    model_awg_channel_bar_init();
    view_awg_channel_bar_init(screen);
}

static void awg_channel_bar_update_cb(void)
{
    model_update_awg_channel_bar();
    view_update_awg_channel_bar();
}

UI_MODULE_REGISTER(awg_channel_bar) = {
    .name             = "awg_channel_bar",
    .init             = awg_channel_bar_init_cb,
    .update           = awg_channel_bar_update_cb,
    .event_init       = event_init_awg_channel_bar,
    .update_period_ms = 100,
};

static void awg_wave_picker_modal_init_cb(lv_obj_t *screen)
{
    awg_data_init_once();
    view_awg_wave_picker_modal_init(screen);
}

UI_MODULE_REGISTER(awg_wave_picker_modal) = {
    .name             = "awg_wave_picker_modal",
    .init             = awg_wave_picker_modal_init_cb,
    .update           = NULL,
    .event_init       = event_init_awg_wave_picker_modal,
    .update_period_ms = 0,
};
