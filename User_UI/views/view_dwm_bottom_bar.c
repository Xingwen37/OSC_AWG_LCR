#include "views/view_dwm_bottom_bar.h"
#include "../common/ui_units.h"
#include "core/ui_module.h"
#include "data/dwm_data.h"
#include "models/model_dwm_bottom_bar.h"

lv_obj_t *view_dwm_bottom_bar;
static lv_obj_t *multi_label;

lv_obj_t *view_dwm_bottom_bar_create(lv_obj_t *parent, uint32_t color,uint32_t color_dim , int32_t x, int32_t y)
{

    // --- 容器代码 (保持不变) ---
    lv_obj_t *cont = lv_obj_create(parent);
    lv_obj_set_style_bg_color(cont, lv_color_hex(UI_COLOR_BG_PANEL), LV_PART_MAIN);
    lv_obj_set_style_radius(cont, 10, LV_PART_MAIN);
    lv_obj_set_size(cont, 150, 110);
    lv_obj_set_style_pad_top(cont, 10, LV_PART_MAIN);
    lv_obj_set_style_border_width(cont, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(cont, lv_color_hex(UI_COLOR_BG_PANEL), LV_PART_MAIN);
    lv_obj_set_pos(cont, x, y);
    lv_obj_set_style_pad_row(cont, 2, 0);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);

    // --- 标签代码 (有修改) ---
    multi_label = lv_label_create(cont);
    lv_label_set_text(multi_label, "");
    lv_obj_set_style_text_color(multi_label, lv_color_hex(color), 0);

    // Apply custom font
    lv_obj_set_style_text_font(multi_label, &font_montserrat_14, 0);


    lv_obj_set_style_border_color(cont, lv_color_hex(color_dim), 0);
    return cont;
}
void view_dwm_bottom_bar_init(lv_obj_t *screen)
{
    view_dwm_bottom_bar = view_dwm_bottom_bar_create(screen, UI_DWM_COLOR_CH1, UI_DWM_COLOR_CH1_DIM, 625, 365);
}

void view_dwm_bottom_bar_update(void)
{
    static uint32_t s_last_seen_version = 0;
    uint32_t v = dwm_data_get_version();
    if (v == s_last_seen_version) return;
    s_last_seen_version = v;

    dwm_state_t s;
    dwm_data_snapshot(&s);
    ui_label_set_val_auto(multi_label,
                          DWM_MEAS_META[s.type].measure_type,
                          DWM_MEAS_META[s.type].name,
                          s.data[s.type],
                          4);
}

/* ---------- ui_kernel 模块注册 ---------- */
static void dwm_bottom_bar_init_cb(lv_obj_t *screen)
{
    dwm_data_init_once();
    model_dwm_bottom_bar_init();
    view_dwm_bottom_bar_init(screen);
}

static void dwm_bottom_bar_update_cb(void)
{
    model_dwm_bottom_bar_update();
    view_dwm_bottom_bar_update();
}

UI_MODULE_REGISTER(dwm_bottom_bar) = {
    .name = "dwm_bottom_bar",
    .init = dwm_bottom_bar_init_cb,
    .update = dwm_bottom_bar_update_cb,
    .event_init = NULL,
    .update_period_ms = 100,
};
