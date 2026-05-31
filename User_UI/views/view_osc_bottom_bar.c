#include "view_osc_bottom_bar.h"
#include "../common/ui_units.h"
#include "core/ui_module.h"
#include "data/osc_data.h"
#include "common/ui_osc_meta.h"  /* osc_get_selected_channel（shared，老 helper） */
#include "models/model_osc_bottom_bar.h"

/* 注册胶水所需：事件绑定由 presenter 提供 */
extern void event_init_osc_bottom_bar(void);

lv_obj_t *view_osc_bottom_bar[UI_CH_COUNT];
lv_obj_t *osc_meas_cont[UI_CH_COUNT];
lv_obj_t *osc_ch_enable_btn[UI_CH_COUNT];

static lv_obj_t *meas_labels[2][OSC_MEAS_BTN_COUNT];

lv_obj_t *view_create_bottom_measure_bar(lv_obj_t *parent,ui_channel_t channel_index,const char* ch_name, lv_obj_t *meas_labels[], uint32_t color,uint32_t color_dim , int32_t x, int32_t y)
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

    for (int i = 0; i < OSC_MEAS_BTN_COUNT; i++)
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

void view_osc_bottom_bar_init(lv_obj_t *screen)
{
    view_osc_bottom_bar[0] = view_create_bottom_measure_bar(screen,UI_CH_1, "OSC CH1", meas_labels[0], UI_OSC_COLOR_CH1, UI_OSC_COLOR_CH1_DIM, 5, 365);
    view_osc_bottom_bar[1] = view_create_bottom_measure_bar(screen,UI_CH_2, "OSC CH2", meas_labels[1], UI_OSC_COLOR_CH2, UI_OSC_COLOR_CH2_DIM, 160, 365);
}

void view_osc_bottom_bar_update(void)
{
    static uint32_t s_last_meas_v = 0;
    static uint32_t s_last_sel_v  = 0;
    uint32_t v_meas = osc_data_get_group_version(OSC_GROUP_MEAS);
    uint32_t v_sel  = osc_data_get_group_version(OSC_GROUP_SELECTION);
    if (v_meas == s_last_meas_v && v_sel == s_last_sel_v) return;
    s_last_meas_v = v_meas;
    s_last_sel_v  = v_sel;

    osc_state_t s;
    osc_data_snapshot(&s);

    if (s.ch_enabled[UI_CH_1] == false && s.ch_enabled[UI_CH_2] == false)
    {
        return;
    }

    /* selected_channel 仍由老 helper 持有（commit 9/10 迁移） */
    ui_channel_t selected_channel = osc_data_get_selected_channel();
    if (selected_channel < UI_CH_COUNT)
    {
        if (s.meas_types[selected_channel] == OSC_MEAS_NONE)
        {
            lv_obj_set_style_border_color(view_osc_bottom_bar[selected_channel],
                                          selected_channel == UI_CH_1 ? lv_color_hex(UI_OSC_COLOR_CH1_DIM) : lv_color_hex(UI_OSC_COLOR_CH2_DIM), 0);
        }
        else
        {
            lv_obj_set_style_border_color(view_osc_bottom_bar[selected_channel],
                                          selected_channel == UI_CH_1 ? lv_color_hex(UI_OSC_COLOR_CH1) : lv_color_hex(UI_OSC_COLOR_CH2), 0);
        }
    }

    for (int i = 0; i < OSC_MEAS_BTN_COUNT; i++)
    {
        if (s.ch_enabled[UI_CH_1])
        {
            if (s.meas_types[UI_CH_1] & OSC_MEAS_META[i].mask)
            {
                lv_obj_remove_flag(meas_labels[UI_CH_1][i], LV_OBJ_FLAG_HIDDEN);
                ui_label_set_val_auto(meas_labels[UI_CH_1][i],
                                    OSC_MEAS_META[i].measure_type,
                                    OSC_MEAS_META[i].name,
                                    s.meas_value[UI_CH_1][i],
                                    4);
            }
            else
            {
                lv_obj_add_flag(meas_labels[UI_CH_1][i], LV_OBJ_FLAG_HIDDEN);
            }
        }
        if (s.ch_enabled[UI_CH_2])
        {
            if (s.meas_types[UI_CH_2] & OSC_MEAS_META[i].mask)
            {
                lv_obj_remove_flag(meas_labels[UI_CH_2][i], LV_OBJ_FLAG_HIDDEN);
                ui_label_set_val_auto(meas_labels[UI_CH_2][i],
                                    OSC_MEAS_META[i].measure_type,
                                    OSC_MEAS_META[i].name,
                                    s.meas_value[UI_CH_2][i],
                                    4);
            }
            else
            {
                lv_obj_add_flag(meas_labels[UI_CH_2][i], LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}

/* ---------- ui_kernel 模块注册 ---------- */
static void osc_bottom_bar_init_cb(lv_obj_t *screen)
{
    osc_data_init_once();
    model_osc_bottom_bar_init();
    view_osc_bottom_bar_init(screen);
}

static void osc_bottom_bar_update_cb(void)
{
    model_osc_bottom_bar_update();
    view_osc_bottom_bar_update();
}

UI_MODULE_REGISTER(osc_bottom_bar) = {
    .name = "osc_bottom_bar",
    .init = osc_bottom_bar_init_cb,
    .update = osc_bottom_bar_update_cb,
    .event_init = event_init_osc_bottom_bar,
    .update_period_ms = 100,
};
