#include "presenter_osc_meas_modal.h"
#include "bridge/ui_backend_cmd.h"
#include "data/osc_data.h"

static void meas_setting_modal_meas_setting_modal_btn_close_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);

    lv_anim_t a;

    switch (code)
    {
    case LV_EVENT_CLICKED:
        /* meas_modal_enabled 属 osc_data；selected_channel 仍属老 helper */
        osc_data_set_meas_modal_enabled(osc_data_get_selected_channel(), false);
        lv_anim_init(&a);
        lv_anim_set_var(&a, view_osc_meas_modal);
        lv_anim_set_exec_cb(&a, ui_anim_drawer_y);         // 绑定执行函数
        lv_anim_set_time(&a, 300);                      // 动画时长 300ms
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out); // 缓出效果 (先快后慢)
        lv_anim_set_values(&a, 5, 110);
        lv_anim_start(&a);
        for (int i = 0; i < OSC_MEAS_BTN_COUNT; i++)
        {
            lv_obj_set_style_border_color(btn_meas[i], lv_color_hex(UI_COLOR_BTN_DIM), 0);
        }
        break;

    default:
        break;
    }
}

static void meas_setting_modal_btn_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *meas_btn = lv_event_get_target(e);
    int channel_index = osc_data_get_selected_channel();  /* shared，老 helper */
    int meas_type = (int)(intptr_t)lv_event_get_user_data(e);
    uint16_t mask = 1 << meas_type;

    switch (code)
    {
    case LV_EVENT_CLICKED:
    {
        if (channel_index >= UI_CH_COUNT) break;  /* 未选中通道时不操作 */

        osc_state_t s;
        osc_data_snapshot(&s);
        uint16_t current_meas_types = s.meas_types[channel_index];
        bool is_enabled = (current_meas_types & mask) != 0;

        switch (channel_index)
        {
        case UI_CH_1:
            lv_obj_set_style_border_color(meas_btn, is_enabled ? lv_color_hex(UI_COLOR_BTN_DIM) : lv_color_hex(UI_OSC_COLOR_CH1), 0);
            break;
        case UI_CH_2:
            lv_obj_set_style_border_color(meas_btn, is_enabled ? lv_color_hex(UI_COLOR_BTN_DIM) : lv_color_hex(UI_OSC_COLOR_CH2), 0);
            break;
        }

        if (is_enabled)
        {
            uint16_t next = current_meas_types & ~mask;
            ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_MEAS_TYPES,
                                        (ui_channel_t)channel_index, 0, 0.0f,
                                        (int32_t)next, (uint32_t)next);
            osc_data_set_meas_types(channel_index, next);
        }
        else
        {
            uint16_t next = current_meas_types | mask;
            ui_backend_cmd_submit_value(UI_BACKEND_DOMAIN_OSC, UI_BACKEND_CMD_OSC_SET_MEAS_TYPES,
                                        (ui_channel_t)channel_index, 0, 0.0f,
                                        (int32_t)next, (uint32_t)next);
            osc_data_set_meas_types(channel_index, next);
        }
        break;
    }
    default:
        break;
    }
}

void event_init_osc_meas_modal()
{
    lv_obj_add_event_cb(osc_meas_modal_btn_close, meas_setting_modal_meas_setting_modal_btn_close_event_cb, LV_EVENT_ALL, NULL);
    for (int i = 0; i < OSC_MEAS_BTN_COUNT; i++)
    {
        lv_obj_add_event_cb(btn_meas[i], meas_setting_modal_btn_event_cb, LV_EVENT_ALL, (void *)(uintptr_t)i);
    }
}
