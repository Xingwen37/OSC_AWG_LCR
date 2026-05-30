#include "presenters/presenter_awg_channel_bar.h"
#include "views/view_awg_wave_picker_modal.h"
#include "data/awg_data.h"

static void awg_channel_bar_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int ch_index = (int)(intptr_t)lv_event_get_user_data(e);

    if (code != LV_EVENT_CLICKED) return;

    awg_state_t s; awg_data_snapshot(&s);
    if (ch_index == s.selected_channel) return;

    lv_obj_move_foreground(view_awg_wave_picker_modal);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, view_awg_wave_picker_modal);
    lv_anim_set_exec_cb(&a, anim_drawer_y);
    lv_anim_set_time(&a, 300);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_values(&a, 100, -120);

    awg_data_set_selected_channel(ch_index);

    uint32_t ch_color = (ch_index == CHANNEL_1) ? UI_AWG_COLOR_CH1 : UI_AWG_COLOR_CH2;
    lv_obj_set_style_border_color(view_awg_wave_picker_modal, lv_color_hex(ch_color), 0);
    signal_wave_type_t wt = s.wave_type[ch_index];
    for (int i = 0; i < WAVE_COUNT; i++) {
        uint32_t c = (wt == i) ? ch_color : UI_COLOR_BTN_DIM;
        lv_obj_set_style_border_color(btn_signal[i], lv_color_hex(c), 0);
    }
    lv_anim_start(&a);
}

void event_init_awg_channel_bar(void)
{
    lv_obj_add_event_cb(view_awg_channel_bar[0], awg_channel_bar_event_cb, LV_EVENT_ALL, (void *)(intptr_t)CHANNEL_1);
    lv_obj_add_event_cb(view_awg_channel_bar[1], awg_channel_bar_event_cb, LV_EVENT_ALL, (void *)(intptr_t)CHANNEL_2);
}
