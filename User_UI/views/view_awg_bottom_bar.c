#include "view_awg_bottom_bar.h"
#include "../common/ui_units.h"
#include "data/awg_data.h"
#include "core/ui_module.h"
#include "../models/model_awg_bottom_bar.h"

extern void event_init_awg_bottom_bar(void);

lv_obj_t *view_awg_bottom_bar[2];
static lv_obj_t *awg_param_labels[2][AWG_PARAM_COUNT];

lv_obj_t *view_awg_bottom_bar_create(lv_obj_t *parent,lv_obj_t *awg_param_labels[], uint32_t color,uint32_t color_dim, int32_t x, int32_t y)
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

    for( int i = 0; i < AWG_PARAM_COUNT; i++)
    {

        awg_param_labels[i] = lv_label_create(cont);
        lv_label_set_text(awg_param_labels[i], "");

        // 设置默认样式
        // lv_obj_set_width(label, LV_PCT(100));
        lv_obj_set_style_text_color(awg_param_labels[i], lv_color_hex(color), 0);
    }

    lv_obj_set_style_border_color(cont, lv_color_hex(color_dim), 0);

    return cont;
}

void view_awg_bottom_bar_init(lv_obj_t *screen)
{
    view_awg_bottom_bar[0] = view_awg_bottom_bar_create(screen,awg_param_labels[0], UI_AWG_COLOR_CH1, UI_AWG_COLOR_CH1_DIM, 315, 365);
    view_awg_bottom_bar[1] = view_awg_bottom_bar_create(screen,awg_param_labels[1], UI_AWG_COLOR_CH2, UI_AWG_COLOR_CH2_DIM, 470, 365);
}

void view_awg_bottom_bar_update(void)
{
    static uint32_t s_last_version = 0;
    uint32_t v = awg_data_get_version();
    if (v == s_last_version) return;
    s_last_version = v;

    awg_state_t s;
    awg_data_snapshot(&s);

    if (!s.ch_enabled[UI_CH_1] && !s.ch_enabled[UI_CH_2]) return;

    if (s.ch_enabled[UI_CH_1])
        lv_obj_set_style_border_color(view_awg_bottom_bar[UI_CH_1], lv_color_hex(UI_AWG_COLOR_CH1), 0);
    if (s.ch_enabled[UI_CH_2])
        lv_obj_set_style_border_color(view_awg_bottom_bar[UI_CH_2], lv_color_hex(UI_AWG_COLOR_CH2), 0);

    for (int i = 0; i < AWG_PARAM_COUNT; i++) {
        if (s.ch_enabled[UI_CH_1]) {
            ui_label_set_val_auto(awg_param_labels[UI_CH_1][i],
                                  AWG_PARAM_META[i].measure_type,
                                  AWG_PARAM_META[i].name,
                                  s.data[UI_CH_1][i],
                                  4);
        }
        if (s.ch_enabled[UI_CH_2]) {
            ui_label_set_val_auto(awg_param_labels[UI_CH_2][i],
                                  AWG_PARAM_META[i].measure_type,
                                  AWG_PARAM_META[i].name,
                                  s.data[UI_CH_2][i],
                                  4);
        }
    }
}

/* ---------- ui_kernel 模块注册（100ms 周期） ---------- */
static void awg_bottom_bar_init_cb(lv_obj_t *screen)
{
    awg_data_init_once();
    model_awg_bottom_bar_init();
    view_awg_bottom_bar_init(screen);
}

static void awg_bottom_bar_update_cb(void)
{
    model_awg_bottom_bar_update();
    view_awg_bottom_bar_update();
}

UI_MODULE_REGISTER(awg_bottom_bar) = {
    .name = "awg_bottom_bar",
    .init = awg_bottom_bar_init_cb,
    .update = awg_bottom_bar_update_cb,
    .event_init = event_init_awg_bottom_bar,
    .update_period_ms = 100,
};
