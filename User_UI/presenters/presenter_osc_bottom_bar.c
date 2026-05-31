#include "presenter_osc_bottom_bar.h"
#include "presenter_osc_meas_modal.h"
#include "views/view_osc_navigation.h"
#include "views/view_osc_cursor_toolbar.h"
#include "data/osc_data.h"

static void bottom_measure_bar_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int ch_index;
    lv_anim_t a;

    switch (code)
    {
    case LV_EVENT_CLICKED:
    {
        osc_state_t s;
        osc_data_snapshot(&s);
        int clicked = (int)(intptr_t)lv_event_get_user_data(e);

        /* meas_modal_enabled 属 osc_data；selected_channel 仍属老 helper */
        if (s.meas_modal_enabled[clicked] && osc_data_get_selected_channel() == clicked)
        {
            return;
        }
        ch_index = clicked;
        osc_data_set_meas_modal_enabled(ch_index, true);
        osc_data_set_selected_channel(ch_index);
        /* 模态在 init 顺序里早于波形，z-order 在波形下方；弹出前提到最前 */
        lv_obj_move_foreground(view_osc_meas_modal);
        lv_anim_init(&a);
        lv_anim_set_var(&a, view_osc_meas_modal);
        lv_anim_set_exec_cb(&a, ui_anim_drawer_y); // 绑定执行函数
        lv_anim_set_time(&a, 300); // 动画时长 300ms
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out); // 缓出效果 (先快后慢)
        lv_anim_set_values(&a, 100 ,-120);

        view_osc_cursor_toolbar_update_border_color();
        osc_data_set_cursor_enabled(osc_data_get_selected_channel(), true);
        view_osc_navigation_update();

        view_osc_cursor_toolbar_update_axis(OSC_AXIS_X, osc_data_get_cursor_axis(osc_data_get_selected_channel(), OSC_AXIS_X));
        view_osc_cursor_toolbar_update_axis(OSC_AXIS_Y, osc_data_get_cursor_axis(osc_data_get_selected_channel(), OSC_AXIS_Y));

        switch (ch_index)
        {
        case UI_CH_1:
            lv_obj_set_style_border_color(view_osc_meas_modal, lv_color_hex(UI_OSC_COLOR_CH1), 0);
            for (int i = 0; i < OSC_MEAS_BTN_COUNT; i++){
                if (s.meas_types[UI_CH_1] & OSC_MEAS_META[i].mask){
                    lv_obj_set_style_border_color(btn_meas[i], lv_color_hex(UI_OSC_COLOR_CH1), 0);
                }else{
                    lv_obj_set_style_border_color(btn_meas[i], lv_color_hex(UI_COLOR_BTN_DIM  ), 0);
                }
            }
            lv_anim_start(&a);
            break;
        case UI_CH_2:
            lv_obj_set_style_border_color(view_osc_meas_modal, lv_color_hex(UI_OSC_COLOR_CH2), 0);
            for (int i = 0; i < OSC_MEAS_BTN_COUNT; i++){
                if (s.meas_types[UI_CH_2] & OSC_MEAS_META[i].mask){
                    lv_obj_set_style_border_color(btn_meas[i], lv_color_hex(UI_OSC_COLOR_CH2), 0);
                }else{
                    lv_obj_set_style_border_color(btn_meas[i], lv_color_hex(UI_COLOR_BTN_DIM  ), 0);
                }
            }
            lv_anim_start(&a);
            break;
        default:
            break;
        }
        break;
    }
    default:
        break;

    }
}

static void osc_ch_enable_btn_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int ch_index = (int)(intptr_t)lv_event_get_user_data(e);

    if (code == LV_EVENT_CLICKED)
    {
        lv_obj_t * label_inside = lv_obj_get_child(osc_ch_enable_btn[ch_index], 0);
        osc_state_t s;
        osc_data_snapshot(&s);
        bool new_enabled = !s.ch_enabled[ch_index];
        osc_data_set_ch_enabled(ch_index, new_enabled);
        if (new_enabled)
        {
            lv_obj_set_style_text_color(label_inside, lv_color_hex(ch_index == UI_CH_1 ? UI_OSC_COLOR_CH1 : UI_OSC_COLOR_CH2) ,0);
        }
        else
        {
            lv_obj_set_style_text_color(label_inside, lv_color_hex(ch_index == UI_CH_1 ? UI_OSC_COLOR_CH1_DIM : UI_OSC_COLOR_CH2_DIM) ,0);
        }
    }
}


void presenter_osc_bottom_bar_update(void)
{
    model_osc_bottom_bar_update();
    view_osc_bottom_bar_update();
}

void event_init_osc_bottom_bar()
{
    lv_obj_add_event_cb(osc_meas_cont[0], bottom_measure_bar_event_cb, LV_EVENT_ALL, (void *)UI_CH_1);
    lv_obj_add_event_cb(osc_meas_cont[1], bottom_measure_bar_event_cb, LV_EVENT_ALL, (void *)UI_CH_2);
    lv_obj_add_event_cb(osc_ch_enable_btn[UI_CH_1], osc_ch_enable_btn_event_cb, LV_EVENT_ALL, (void *)UI_CH_1);
    lv_obj_add_event_cb(osc_ch_enable_btn[UI_CH_2], osc_ch_enable_btn_event_cb, LV_EVENT_ALL, (void *)UI_CH_2);
}
