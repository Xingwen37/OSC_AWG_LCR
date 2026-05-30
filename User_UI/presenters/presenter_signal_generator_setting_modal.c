#include "presenter_signal_generator_setting_modal.h"

static void signal_generator_setting_modal_btn_close_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *signal_setting_modal = lv_event_get_target(e);

    lv_anim_t a;

    switch (code)
    {
    case LV_EVENT_CLICKED:
        lv_anim_init(&a);
        lv_anim_set_var(&a, view_signal_setting_modal);
        lv_anim_set_exec_cb(&a, anim_drawer_y); // 绑定执行函数
        lv_anim_set_time(&a, 300); // 动画时长 300ms
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out); // 缓出效果 (先快后慢)
        lv_anim_set_values(&a, 5 , 110);
        lv_anim_start(&a);
        for (int i = 0; i < WAVE_COUNT; i++){
            lv_obj_set_style_border_color(btn_signal[i], lv_color_hex(UI_COLOR_BTN_DIM  ), 0);
        }

        awg_set_selected_channel(CHANNEL_NONE);
        break;

    default:
        break;
    }
}

static void signal_generator_setting_modal_btn_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *current_sgnal_btn = NULL;
    int channel_index = awg_get_selected_channel();
    int wave_type;
    int last_wave_type;
    static bool ch1_is_enabled = false;
    static bool ch2_is_enabled = false;
    switch (code)
    {
    case LV_EVENT_CLICKED:
        current_sgnal_btn = lv_event_get_target(e);
        wave_type = (int)(intptr_t)lv_event_get_user_data(e);
        for (int i = 0; i < WAVE_COUNT; i++){
            lv_obj_set_style_border_color(btn_signal[i], lv_color_hex(UI_COLOR_BTN_DIM  ), 0);
        }
            if(awg_get_wave_type(channel_index) == wave_type)
            {
                awg_set_wave_type(channel_index, WAVE_NONSE);
            }
            else
            {
                switch (channel_index)
                {
                case CHANNEL_1:
                    lv_obj_set_style_border_color(current_sgnal_btn, lv_color_hex(UI_AWG_COLOR_CH1), 0);
                    break;
                case CHANNEL_2:
                    lv_obj_set_style_border_color(current_sgnal_btn, lv_color_hex(UI_AWG_COLOR_CH2), 0);
                default:
                    break;
                }
                awg_set_wave_type(channel_index, wave_type);
            }


        break;
    default:
        break;
    }
}

void event_init_signal_generator_setting_modal()
{
    lv_obj_add_event_cb(signal_setting_modal_btn_close, signal_generator_setting_modal_btn_close_event_cb, LV_EVENT_ALL, NULL);
    for(int i = 0; i < WAVE_COUNT; i++)
    {
        lv_obj_add_event_cb(btn_signal[i], signal_generator_setting_modal_btn_event_cb, LV_EVENT_ALL, (void *)(intptr_t)WAVE_TYPE[i].wave_type);
    }
}
