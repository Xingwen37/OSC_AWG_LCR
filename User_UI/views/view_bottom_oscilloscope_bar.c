#include "view_bottom_oscilloscope_bar.h"
#include "../common/ui_helpers.h"

lv_obj_t *view_bottom_oscilloscope_bar[CHANNEL_COUNT];
lv_obj_t *osc_meas_cont[CHANNEL_COUNT];
lv_obj_t *osc_ch_enable_btn[CHANNEL_COUNT];

static lv_obj_t *meas_labels[2][meas_btn_count];

lv_obj_t *view_create_bottom_measure_bar(lv_obj_t *parent,channel_index_t channel_index,const char* ch_name, lv_obj_t *meas_labels[], uint32_t color,uint32_t color_dim , int32_t x, int32_t y)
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

    for (int i = 0; i < meas_btn_count; i++)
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

void view_bottom_oscilloscope_bar_init(lv_obj_t *screen)
{
    view_bottom_oscilloscope_bar[0] = view_create_bottom_measure_bar(screen,CHANNEL_1, "OSC CH1", meas_labels[0], UI_OSC_COLOR_CH1, UI_OSC_COLOR_CH1_DIM, 5, 365);
    view_bottom_oscilloscope_bar[1] = view_create_bottom_measure_bar(screen,CHANNEL_2, "OSC CH2", meas_labels[1], UI_OSC_COLOR_CH2, UI_OSC_COLOR_CH2_DIM, 160, 365);
}

void view_update_bottom_oscilloscope_bar(void)
{
    if (osc_get_enabled(CHANNEL_1) == false && osc_get_enabled(CHANNEL_2) == false)
    {
        return;
    }
    channel_index_t selected_channel = osc_get_selected_channel();
    if (selected_channel < CHANNEL_COUNT)
    {
        if (osc_get_meas_types(selected_channel) == MEAS_NONE)
        {
            lv_obj_set_style_border_color(view_bottom_oscilloscope_bar[selected_channel],
                                          selected_channel == CHANNEL_1 ? lv_color_hex(UI_OSC_COLOR_CH1_DIM) : lv_color_hex(UI_OSC_COLOR_CH2_DIM), 0);
        }
        else
        {
            lv_obj_set_style_border_color(view_bottom_oscilloscope_bar[selected_channel],
                                          selected_channel == CHANNEL_1 ? lv_color_hex(UI_OSC_COLOR_CH1) : lv_color_hex(UI_OSC_COLOR_CH2), 0);
        }
    }

    for (int i = 0; i < meas_btn_count; i++)
    {
        if (osc_get_enabled(CHANNEL_1))
        {
            if (osc_get_meas_types(CHANNEL_1) & MEAS_META[i].mask)
            {
                lv_obj_remove_flag(meas_labels[CHANNEL_1][i], LV_OBJ_FLAG_HIDDEN);
                float value = osc_get_data(CHANNEL_1, i);
                lv_label_set_val_auto(meas_labels[CHANNEL_1][i],
                                    MEAS_META[i].measure_type,
                                    MEAS_META[i].name,
                                    value,
                                    4);
            }
            else
            {
                lv_obj_add_flag(meas_labels[CHANNEL_1][i], LV_OBJ_FLAG_HIDDEN);
            }
        }
        if (osc_get_enabled(CHANNEL_2))
        {
            if (osc_get_meas_types(CHANNEL_2) & MEAS_META[i].mask)
            {
                lv_obj_remove_flag(meas_labels[CHANNEL_2][i], LV_OBJ_FLAG_HIDDEN);
                float value = osc_get_data(CHANNEL_2, i);
                lv_label_set_val_auto(meas_labels[CHANNEL_2][i],
                                    MEAS_META[i].measure_type,
                                    MEAS_META[i].name,
                                    value,
                                    4);
            }
            else
            {
                lv_obj_add_flag(meas_labels[CHANNEL_2][i], LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}
