#include "presenter_bottom_oscilloscope_bar.h"
#include "presenter_osc_meas_setting_modal.h"
#include "views/view_oscilloscope_navigation.h"
#include "views/view_oscilloscope_cursors_toolbar.h"

static void bottom_measure_bar_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *bottom_measure_bar = lv_event_get_target(e);
    int ch_index;

    lv_anim_t a;

    switch (code)
    {
    case LV_EVENT_CLICKED:

        if(osc_get_meas_modal_enabled((int)(intptr_t)lv_event_get_user_data(e)) && osc_get_selected_channel() == (int)(intptr_t)lv_event_get_user_data(e))
        {
            return;
        }
        ch_index = (int)(intptr_t)lv_event_get_user_data(e);
        osc_set_meas_modal_enabled(ch_index, true);
        osc_set_selected_channel(ch_index);
        lv_anim_init(&a);
        lv_anim_set_var(&a, view_osc_meas_setting_modal);
        lv_anim_set_exec_cb(&a, anim_drawer_y); // 绑定执行函数
        lv_anim_set_time(&a, 300); // 动画时长 300ms
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out); // 缓出效果 (先快后慢)
        lv_anim_set_values(&a, 100 ,-120);

        view_update_oscilloscope_cursor_toolbar_border_color();
        osc_set_cursor_enabled(osc_get_selected_channel(), true);
        view_update_oscilloscope_navigation();

        view_update_oscilloscope_cursor_toolbar_axis(X, osc_get_cursor_axis(osc_get_selected_channel(), X));
        view_update_oscilloscope_cursor_toolbar_axis(Y, osc_get_cursor_axis(osc_get_selected_channel(), Y));

        switch (ch_index)
        {
        case CHANNEL_1:
            lv_obj_set_style_border_color(view_osc_meas_setting_modal, lv_color_hex(UI_OSC_COLOR_CH1), 0);
            for (int i = 0; i < meas_btn_count; i++){
                if (osc_get_meas_types(CHANNEL_1) & MEAS_META[i].mask){
                    lv_obj_set_style_border_color(btn_meas[i], lv_color_hex(UI_OSC_COLOR_CH1), 0);
                }else{
                    lv_obj_set_style_border_color(btn_meas[i], lv_color_hex(UI_COLOR_BTN_DIM  ), 0);
                }
            }
            lv_anim_start(&a);
            break;
        case CHANNEL_2:
            lv_obj_set_style_border_color(view_osc_meas_setting_modal, lv_color_hex(UI_OSC_COLOR_CH2), 0);
            for (int i = 0; i < meas_btn_count; i++){
                if (osc_get_meas_types(CHANNEL_2) & MEAS_META[i].mask){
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
    default:
        break;

    }
}

static void osc_ch_enable_btn_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *bottom_measure_bar = lv_event_get_target(e);
    int ch_index = (int)(intptr_t)lv_event_get_user_data(e);

    if (code == LV_EVENT_CLICKED)
    {
        lv_obj_t * label_inside = lv_obj_get_child(osc_ch_enable_btn[ch_index], 0);
            osc_set_enabled(ch_index, !osc_get_enabled(ch_index));
            if(osc_get_enabled(ch_index) == true)
            {
                lv_obj_set_style_text_color(label_inside, lv_color_hex(ch_index == CHANNEL_1 ? UI_OSC_COLOR_CH1 : UI_OSC_COLOR_CH2) ,0);
            }
            else
            {
                lv_obj_set_style_text_color(label_inside, lv_color_hex(ch_index == CHANNEL_1 ? UI_OSC_COLOR_CH1_DIM : UI_OSC_COLOR_CH2_DIM) ,0);
            }

    }
}


void presenter_update_bottom_oscilloscope_bar(void)
{
    model_update_bottom_oscilloscope_bar();
    view_update_bottom_oscilloscope_bar();
}

void event_init_bottom_oscilloscope_bar()
{
    lv_obj_add_event_cb(osc_meas_cont[0], bottom_measure_bar_event_cb, LV_EVENT_ALL, (void *)CHANNEL_1);
    lv_obj_add_event_cb(osc_meas_cont[1], bottom_measure_bar_event_cb, LV_EVENT_ALL, (void *)CHANNEL_2);
    lv_obj_add_event_cb(osc_ch_enable_btn[CHANNEL_1], osc_ch_enable_btn_event_cb, LV_EVENT_ALL, (void *)CHANNEL_1);
    lv_obj_add_event_cb(osc_ch_enable_btn[CHANNEL_2], osc_ch_enable_btn_event_cb, LV_EVENT_ALL, (void *)CHANNEL_2);
}
