#include "view_osc_channel_bar.h"
#include "view_osc_meas_picker_modal.h"
#include "models/model_osc_channel_bar.h"
#include "presenters/presenter_osc_channel_bar.h"
#include "presenters/presenter_osc_meas_picker_modal.h"
#include "../common/ui_units.h"
#include "core/ui_module.h"
#include "data/osc_data.h"

lv_obj_t *view_osc_channel_bar[CHANNEL_COUNT];
lv_obj_t *osc_meas_cont[CHANNEL_COUNT];
lv_obj_t *osc_ch_enable_btn[CHANNEL_COUNT];

static lv_obj_t *meas_labels[2][OSC_MEAS_IDX_COUNT];

lv_obj_t *view_create_osc_channel_bar(lv_obj_t *parent,channel_index_t channel_index,const char* ch_name, lv_obj_t *meas_labels[], uint32_t color,uint32_t color_dim , int32_t x, int32_t y)
{
    //--- 1. 容器：包裹所有组件 ---
    lv_obj_t *cont = lv_obj_create(parent);
    lv_obj_set_style_bg_color(cont, lv_color_hex(UI_COLOR_BG_PANEL), LV_PART_MAIN);

    lv_obj_set_style_radius(cont, 10, LV_PART_MAIN);
    lv_obj_set_size(cont, 150, 110);
    lv_obj_set_style_pad_top(cont, 10, LV_PART_MAIN);

    lv_obj_set_style_border_width(cont, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(cont, lv_color_hex(UI_COLOR_BG_PANEL), LV_PART_MAIN);

    lv_obj_set_pos(cont, x, y);
    lv_obj_remove_flag(cont, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_set_style_pad_row(cont, 0, 0);

    osc_meas_cont[channel_index] = lv_obj_create(cont);
    lv_obj_set_size(osc_meas_cont[channel_index], 150, 75);
    lv_obj_align(osc_meas_cont[channel_index], LV_ALIGN_TOP_MID, 0, -8);
    lv_obj_set_style_pad_top(osc_meas_cont[channel_index], 0, LV_PART_MAIN);
    lv_obj_set_style_pad_row(osc_meas_cont[channel_index], 0, 0);
    lv_obj_set_style_border_width(osc_meas_cont[channel_index], 0, LV_PART_MAIN);
    lv_obj_set_style_bg_color(osc_meas_cont[channel_index], lv_color_hex(UI_COLOR_BG_PANEL), LV_PART_MAIN);
    lv_obj_set_flex_flow(osc_meas_cont[channel_index], LV_FLEX_FLOW_COLUMN);

    for (int i = 0; i < OSC_MEAS_IDX_COUNT; i++)
    {

        meas_labels[i] = lv_label_create(osc_meas_cont[channel_index]);

        // 设置默认样式
        // lv_obj_set_width(meas_labels[i], LV_PCT(100));
        lv_obj_set_style_text_color(meas_labels[i], lv_color_hex(color), 0);

        // 默认先隐藏所有，等待 Presenter 唤醒
        lv_obj_add_flag(meas_labels[i], LV_OBJ_FLAG_HIDDEN);
    }

    osc_ch_enable_btn[channel_index] = lv_obj_create(cont);
    lv_obj_set_size(osc_ch_enable_btn[channel_index], 140, 27);
    lv_obj_align(osc_ch_enable_btn[channel_index], LV_ALIGN_BOTTOM_MID, 0, 18);
    lv_obj_set_style_pad_bottom(osc_ch_enable_btn[channel_index], 0,LV_PART_MAIN );
    lv_obj_set_style_border_width(osc_ch_enable_btn[channel_index], 0, LV_PART_MAIN);
    lv_obj_set_style_bg_color(osc_ch_enable_btn[channel_index], lv_color_hex(UI_COLOR_BG_PANEL), LV_PART_MAIN);

    lv_obj_t * btn_label = lv_label_create(osc_ch_enable_btn[channel_index]);
    lv_obj_set_style_text_font(btn_label, &lv_font_montserrat_20 , 0);
    lv_label_set_text(btn_label, ch_name);
    lv_obj_set_style_text_color(btn_label, lv_color_hex(color_dim), 0);
    lv_obj_set_style_border_color(cont, lv_color_hex(color_dim), 0);
    lv_obj_align(btn_label, LV_ALIGN_BOTTOM_MID, 0 ,-2);
    return cont;
}

void view_osc_channel_bar_init(lv_obj_t *screen)
{
    view_osc_channel_bar[0] = view_create_osc_channel_bar(screen,CHANNEL_1, "OSC CH1", meas_labels[0], UI_OSC_COLOR_CH1, UI_OSC_COLOR_CH1_DIM, 5, 365);
    view_osc_channel_bar[1] = view_create_osc_channel_bar(screen,CHANNEL_2, "OSC CH2", meas_labels[1], UI_OSC_COLOR_CH2, UI_OSC_COLOR_CH2_DIM, 160, 365);
}

void view_update_osc_channel_bar(void)
{
    static uint32_t s_last_seen_version = 0;
    uint32_t v = osc_data_get_version();
    if (v == s_last_seen_version) return;
    s_last_seen_version = v;

    osc_state_t s;
    osc_data_snapshot(&s);

    if (!s.meas_bar_enabled[CHANNEL_1] && !s.meas_bar_enabled[CHANNEL_2]) return;

    if (s.selected_channel < CHANNEL_COUNT) {
        uint32_t border = (s.meas_types[s.selected_channel] == MEAS_NONE)
            ? (s.selected_channel == CHANNEL_1 ? UI_OSC_COLOR_CH1_DIM : UI_OSC_COLOR_CH2_DIM)
            : (s.selected_channel == CHANNEL_1 ? UI_OSC_COLOR_CH1     : UI_OSC_COLOR_CH2);
        lv_obj_set_style_border_color(view_osc_channel_bar[s.selected_channel],
                                      lv_color_hex(border), 0);
    }

    for (int i = 0; i < OSC_MEAS_IDX_COUNT; i++) {
        for (int ch = 0; ch < CHANNEL_COUNT; ch++) {
            if (!s.meas_bar_enabled[ch]) continue;
            if (s.meas_types[ch] & OSC_MEAS_META[i].mask) {
                lv_obj_remove_flag(meas_labels[ch][i], LV_OBJ_FLAG_HIDDEN);
                lv_label_set_val_auto(meas_labels[ch][i],
                                      OSC_MEAS_META[i].measure_type,
                                      OSC_MEAS_META[i].name,
                                      s.meas_data[ch][i],
                                      4);
            } else {
                lv_obj_add_flag(meas_labels[ch][i], LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}

static void osc_channel_bar_init_cb(lv_obj_t *screen)
{
    osc_data_init_once();
    model_osc_channel_bar_init();
    view_osc_channel_bar_init(screen);
}

static void osc_channel_bar_update_cb(void)
{
    model_update_osc_channel_bar();
    view_update_osc_channel_bar();
}

UI_MODULE_REGISTER(osc_channel_bar) = {
    .name             = "osc_channel_bar",
    .init             = osc_channel_bar_init_cb,
    .update           = osc_channel_bar_update_cb,
    .event_init       = event_init_osc_channel_bar,
    .update_period_ms = 100,
};

static void osc_meas_picker_modal_init_cb(lv_obj_t *screen)
{
    osc_data_init_once();
    view_osc_meas_picker_modal_init(screen);
}

UI_MODULE_REGISTER(osc_meas_picker_modal) = {
    .name             = "osc_meas_picker_modal",
    .init             = osc_meas_picker_modal_init_cb,
    .update           = NULL,
    .event_init       = event_init_osc_meas_picker_modal,
    .update_period_ms = 0,
};
