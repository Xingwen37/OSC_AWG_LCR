#include "views/view_bottom_multimeter_bar.h"
#include "../common/ui_helpers.h"

lv_obj_t *view_bottom_multimeter_bar;
static lv_obj_t *multi_label;

lv_obj_t *view_create_bottom_multimeter_bar(lv_obj_t *parent, uint32_t color,uint32_t color_dim , int32_t x, int32_t y)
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
    lv_obj_set_style_text_color(multi_label, lv_color_hex(color), 0);

    // Apply custom font
    lv_obj_set_style_text_font(multi_label, &font_montserrat_14, 0);


    lv_obj_set_style_border_color(cont, lv_color_hex(color_dim), 0);
    return cont;
}
void view_bottom_multimeter_bar_init(lv_obj_t *screen)
{
    view_bottom_multimeter_bar = view_create_bottom_multimeter_bar(screen, UI_DWM_COLOR_CH1, UI_DWM_COLOR_CH1_DIM, 625, 365);
}

void view_update_bottom_multimeter_bar(void)
{
    multimeter_type_t type = dwm_get_type();
    float data = dwm_get_data(type);
    lv_label_set_val_auto(multi_label, 
                          MULTIMETER_META[type].measure_type,
                          MULTIMETER_META[type].name,
                          data,
                          4);
}
