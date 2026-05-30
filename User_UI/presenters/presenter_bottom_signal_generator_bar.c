#include "presenters/presenter_bottom_signal_generator_bar.h"
#include "views/view_signal_setting_modal.h"

static void bottom_signal_generator_bar_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *bottom_signal_generator_bar = lv_event_get_target(e);
    int ch_index = (int)(intptr_t)lv_event_get_user_data(e);

    lv_anim_t a;

    switch (code)
    {
    case LV_EVENT_CLICKED:
        if (ch_index == awg_get_selected_channel())
        {
            return;
        }
        ch_index = (int)(intptr_t)lv_event_get_user_data(e);
        lv_anim_init(&a);
        lv_anim_set_var(&a, view_signal_setting_modal);
        lv_anim_set_exec_cb(&a, anim_drawer_y);         // 绑定执行函数
        lv_anim_set_time(&a, 300);                      // 动画时长 300ms
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out); // 缓出效果 (先快后慢)
        lv_anim_set_values(&a, 100, -120);
        awg_set_selected_channel(ch_index);
        switch (ch_index)
        {
        case CHANNEL_1:
            lv_obj_set_style_border_color(view_signal_setting_modal, lv_color_hex(UI_AWG_COLOR_CH1), 0);
            for (int i = 0; i < WAVE_COUNT; i++)
            {
                if (awg_get_wave_type(CHANNEL_1) == i)
                {
                    lv_obj_set_style_border_color(btn_signal[awg_get_wave_type(CHANNEL_1)], lv_color_hex(UI_AWG_COLOR_CH1), 0);
                }
                else
                {
                    lv_obj_set_style_border_color(btn_signal[i], lv_color_hex(UI_COLOR_BTN_DIM), 0);
                }
            }
            lv_anim_start(&a);
            break;
        case CHANNEL_2:
            lv_obj_set_style_border_color(view_signal_setting_modal, lv_color_hex(UI_AWG_COLOR_CH2), 0);
            for (int i = 0; i < WAVE_COUNT; i++)
            {
                if (awg_get_wave_type(CHANNEL_2) == i)
                {
                    lv_obj_set_style_border_color(btn_signal[awg_get_wave_type(CHANNEL_2)], lv_color_hex(UI_AWG_COLOR_CH2), 0);
                }
                else
                {
                    lv_obj_set_style_border_color(btn_signal[i], lv_color_hex(UI_COLOR_BTN_DIM), 0);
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

void event_init_bottom_signal_generator_bar()
{
    lv_obj_add_event_cb(view_bottom_signal_generator_bar[0], bottom_signal_generator_bar_event_cb, LV_EVENT_ALL, (void *)(intptr_t)CHANNEL_1);
    lv_obj_add_event_cb(view_bottom_signal_generator_bar[1], bottom_signal_generator_bar_event_cb, LV_EVENT_ALL, (void *)(intptr_t)CHANNEL_2);
}
