#include "presenter_osc_channel_bar.h"
#include "presenter_osc_meas_picker_modal.h"
#include "views/view_osc_toolbar_tabs.h"
#include "views/view_osc_cursors_panel.h"
#include "data/osc_data.h"

static void osc_channel_bar_click_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int ch_index = (int)(intptr_t)lv_event_get_user_data(e);

    lv_anim_t a;

    if (code != LV_EVENT_CLICKED) return;

    osc_state_t s; osc_data_snapshot(&s);
    if (s.meas_modal_enabled[ch_index] && s.selected_channel == ch_index) return;

    osc_data_set_meas_modal_enabled(ch_index, true);
    osc_data_set_selected_channel(ch_index);
    lv_obj_move_foreground(view_osc_meas_picker_modal);
    lv_anim_init(&a);
    lv_anim_set_var(&a, view_osc_meas_picker_modal);
    lv_anim_set_exec_cb(&a, anim_drawer_y);
    lv_anim_set_time(&a, 300);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_values(&a, 100 ,-120);

    view_update_osc_cursors_panel_border_color();
    osc_data_set_cursor_enabled(ch_index, true);
    view_update_osc_toolbar_tabs();

    /* 重新 snapshot 以反映上面 set 引起的变化 */
    osc_data_snapshot(&s);
    view_update_osc_cursors_panel_axis(X, s.cursor_axis[ch_index][X]);
    view_update_osc_cursors_panel_axis(Y, s.cursor_axis[ch_index][Y]);

    uint32_t ch_color = (ch_index == CHANNEL_1) ? UI_OSC_COLOR_CH1 : UI_OSC_COLOR_CH2;
    lv_obj_set_style_border_color(view_osc_meas_picker_modal, lv_color_hex(ch_color), 0);
    for (int i = 0; i < OSC_MEAS_IDX_COUNT; i++) {
        uint32_t c = (s.meas_types[ch_index] & OSC_MEAS_META[i].mask) ? ch_color : UI_COLOR_BTN_DIM;
        lv_obj_set_style_border_color(btn_meas[i], lv_color_hex(c), 0);
    }
    lv_anim_start(&a);
}

static void osc_ch_enable_btn_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int ch_index = (int)(intptr_t)lv_event_get_user_data(e);

    if (code != LV_EVENT_CLICKED) return;

    osc_state_t s; osc_data_snapshot(&s);
    bool new_enabled = !s.meas_bar_enabled[ch_index];
    osc_data_set_meas_bar_enabled(ch_index, new_enabled);

    lv_obj_t *label_inside = lv_obj_get_child(osc_ch_enable_btn[ch_index], 0);
    uint32_t color = new_enabled
        ? (ch_index == CHANNEL_1 ? UI_OSC_COLOR_CH1     : UI_OSC_COLOR_CH2)
        : (ch_index == CHANNEL_1 ? UI_OSC_COLOR_CH1_DIM : UI_OSC_COLOR_CH2_DIM);
    lv_obj_set_style_text_color(label_inside, lv_color_hex(color), 0);
}

void event_init_osc_channel_bar(void)
{
    lv_obj_add_event_cb(osc_meas_cont[0], osc_channel_bar_click_cb, LV_EVENT_ALL, (void *)CHANNEL_1);
    lv_obj_add_event_cb(osc_meas_cont[1], osc_channel_bar_click_cb, LV_EVENT_ALL, (void *)CHANNEL_2);
    lv_obj_add_event_cb(osc_ch_enable_btn[CHANNEL_1], osc_ch_enable_btn_event_cb, LV_EVENT_ALL, (void *)CHANNEL_1);
    lv_obj_add_event_cb(osc_ch_enable_btn[CHANNEL_2], osc_ch_enable_btn_event_cb, LV_EVENT_ALL, (void *)CHANNEL_2);
}
