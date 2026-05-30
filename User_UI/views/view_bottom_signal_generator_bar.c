#include "view_bottom_signal_generator_bar.h"
#include "../common/ui_helpers.h"

lv_obj_t *view_bottom_signal_generator_bar[2];
static lv_obj_t *signal_labels[2][signal_data_count];

lv_obj_t *view_create_bottom_signal_generator_bar(lv_obj_t *parent,lv_obj_t *signal_labels[], uint32_t color,uint32_t color_dim, int32_t x, int32_t y)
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

void view_bottom_signal_generator_bar_init(lv_obj_t *screen)
{
    view_bottom_signal_generator_bar[0] = view_create_bottom_signal_generator_bar(screen,signal_labels[0], UI_AWG_COLOR_CH1, UI_AWG_COLOR_CH1_DIM, 315, 365);
    view_bottom_signal_generator_bar[1] = view_create_bottom_signal_generator_bar(screen,signal_labels[1], UI_AWG_COLOR_CH2, UI_AWG_COLOR_CH2_DIM, 470, 365);
}

void view_update_bottom_signal_generator_bar(void)
{
    if(awg_get_enabled(CHANNEL_1) == false && awg_get_enabled(CHANNEL_2) == false)
    {
        return;
    }

    if(awg_get_enabled(CHANNEL_1))
    {
        lv_obj_set_style_border_color(view_bottom_signal_generator_bar[CHANNEL_1], lv_color_hex(UI_AWG_COLOR_CH1), 0);
    }
    if(awg_get_enabled(CHANNEL_2))
    {
        lv_obj_set_style_border_color(view_bottom_signal_generator_bar[CHANNEL_2], lv_color_hex(UI_AWG_COLOR_CH2), 0);
    }

    for( int i = 0; i < signal_data_count; i++)
    {
        if(awg_get_enabled(CHANNEL_1)){
            float value = awg_get_data(CHANNEL_1, i);
            lv_label_set_val_auto(signal_labels[CHANNEL_1][i],
                                SIGNAL_DATA_META[i].measure_type,
                                SIGNAL_DATA_META[i].name,
                                value,
                                4);
        }
        if(awg_get_enabled(CHANNEL_2)){
            float value = awg_get_data(CHANNEL_2, i);
            lv_label_set_val_auto(signal_labels[CHANNEL_2][i],
                                SIGNAL_DATA_META[i].measure_type,
                                SIGNAL_DATA_META[i].name,
                                value,
                                4);
        }
    }
}
