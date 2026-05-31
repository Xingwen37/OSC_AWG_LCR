#include "presenter_awg_param_modal.h"
#include "data/awg_data.h"

static void awg_param_modal_btn_close_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *awg_param_modal = lv_event_get_target(e);

    lv_anim_t a;

    switch (code)
    {
    case LV_EVENT_CLICKED:
        lv_anim_init(&a);
        lv_anim_set_var(&a, view_awg_param_modal);
        lv_anim_set_exec_cb(&a, ui_anim_drawer_y); // 绑定执行函数
        lv_anim_set_time(&a, 300); // 动画时长 300ms
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out); // 缓出效果 (先快后慢)
        lv_anim_set_values(&a, 5 , 110);
        lv_anim_start(&a);
        for (int i = 0; i < AWG_WAVE_COUNT; i++){
            lv_obj_set_style_border_color(btn_signal[i], lv_color_hex(UI_COLOR_BTN_DIM  ), 0);
        }

        awg_data_set_selected_channel(UI_CH_NONE);
        break;

    default:
        break;
    }
}

static void awg_param_modal_btn_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *current_sgnal_btn = NULL;
    int channel_index = awg_data_get_selected_channel();
    int wave_type;
    int last_wave_type;
    static bool ch1_is_enabled = false;
    static bool ch2_is_enabled = false;
    switch (code)
    {
    case LV_EVENT_CLICKED:
        current_sgnal_btn = lv_event_get_target(e);
        wave_type = (int)(intptr_t)lv_event_get_user_data(e);
        for (int i = 0; i < AWG_WAVE_COUNT; i++){
            lv_obj_set_style_border_color(btn_signal[i], lv_color_hex(UI_COLOR_BTN_DIM  ), 0);
        }
            if(awg_data_get_wave_type(channel_index) == wave_type)
            {
                awg_data_set_wave_type(channel_index, AWG_WAVE_NONE);
            }
            else
            {
                switch (channel_index)
                {
                case UI_CH_1:
                    lv_obj_set_style_border_color(current_sgnal_btn, lv_color_hex(UI_AWG_COLOR_CH1), 0);
                    break;
                case UI_CH_2:
                    lv_obj_set_style_border_color(current_sgnal_btn, lv_color_hex(UI_AWG_COLOR_CH2), 0);
                default:
                    break;
                }
                awg_data_set_wave_type(channel_index, wave_type);
            }


        break;
    default:
        break;
    }
}

void event_init_awg_param_modal()
{
    lv_obj_add_event_cb(awg_param_modal_btn_close, awg_param_modal_btn_close_event_cb, LV_EVENT_ALL, NULL);
    for(int i = 0; i < AWG_WAVE_COUNT; i++)
    {
        lv_obj_add_event_cb(btn_signal[i], awg_param_modal_btn_event_cb, LV_EVENT_ALL, (void *)(intptr_t)AWG_WAVE_META[i].wave_type);
    }
}
