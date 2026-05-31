#include "view_awg_param_modal.h"
#include "../common/ui_units.h"
#include "core/ui_module.h"

extern void event_init_awg_param_modal(void);

lv_obj_t * view_awg_param_modal;
lv_obj_t * awg_param_modal_btn_close;
lv_obj_t * btn_signal[AWG_WAVE_COUNT];

static lv_obj_t *view_create_btn_toggle(lv_obj_t* parent, const char* label_text, int32_t x, int32_t y)
{
    lv_obj_t * btn = lv_btn_create(parent);
    lv_obj_set_size(btn, 70, 35);
    lv_obj_set_style_bg_opa(btn, 0, 0);
    lv_obj_set_style_shadow_opa(btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btn, 2, 0);
    lv_obj_set_style_radius(btn, 3, 0);

    lv_obj_set_style_border_color(btn, lv_color_hex(UI_COLOR_BTN_DIM), 0);

    lv_obj_align(btn, LV_ALIGN_TOP_LEFT, x, y);

    lv_obj_t * label = lv_label_create(btn);
    lv_label_set_text(label, label_text);
    lv_obj_center(label);

    return btn;
}

lv_obj_t * view_awg_param_modal_create(lv_obj_t* parent, int32_t x, int32_t y)
{
    lv_obj_t *cont = lv_obj_create(parent);
    lv_obj_set_size(cont, 305, 110);

    // 2. 关键定位：初始位置在屏幕底部之外 (隐藏)
    lv_obj_align(cont, LV_ALIGN_BOTTOM_LEFT, 0, -10); // y偏移量 = 高度，即完全藏在下面
    
    lv_obj_set_style_bg_color(cont, lv_color_hex(UI_COLOR_BG_PANEL), LV_PART_MAIN);
    lv_obj_set_style_border_side(cont, LV_BORDER_SIDE_TOP, 0); // 只显示顶边框
    lv_obj_set_style_border_color(cont, lv_color_hex(UI_AWG_COLOR_CH1), 0); 
    lv_obj_set_style_border_width(cont, 4, 0);
    lv_obj_set_style_radius(cont, 10, 0); // 顶部圆角
    lv_obj_set_style_bg_opa(cont, 230, LV_PART_MAIN); // 不透明
    lv_obj_remove_flag(cont, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_set_pos(cont, x, y);

    awg_param_modal_btn_close = lv_btn_create(cont);
    lv_obj_set_size(awg_param_modal_btn_close, 260, 12);

    lv_obj_align(awg_param_modal_btn_close, LV_ALIGN_TOP_MID, 0, -20);

    lv_obj_set_style_border_width(awg_param_modal_btn_close, 0, 0);
    lv_obj_set_style_bg_opa(awg_param_modal_btn_close, 0, 0);
    lv_obj_set_style_shadow_opa(awg_param_modal_btn_close, LV_OPA_TRANSP, 0);

    lv_obj_t * arrow = lv_label_create(awg_param_modal_btn_close);
    lv_label_set_text(arrow, LV_SYMBOL_DOWN);
    lv_obj_set_size(arrow, 20, 12);
    lv_obj_set_style_text_color(arrow, lv_color_white(), 0);
    lv_obj_center(arrow);

    for(int i = 0; i < AWG_WAVE_COUNT; i++)
    {
        btn_signal[i] = view_create_btn_toggle(cont, AWG_WAVE_META[i].name, -15 + (i % 4) * 75, (i / 4) * 40);
    }

    return cont;
}

void view_awg_param_modal_init(lv_obj_t * screen)
{
    view_awg_param_modal = view_awg_param_modal_create(screen, 315, 110);
}

/* ---------- ui_kernel 模块注册（事件驱动，无周期 update） ---------- */
UI_MODULE_REGISTER(awg_param_modal) = {
    .name = "awg_param_modal",
    .init = view_awg_param_modal_init,
    .update = NULL,
    .event_init = event_init_awg_param_modal,
    .update_period_ms = 0,
};