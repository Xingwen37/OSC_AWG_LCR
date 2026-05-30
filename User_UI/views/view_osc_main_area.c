#include "view_osc_main_area.h"
#include "../common/ui_conf.h"
#include "../common/ui_osc_types.h"
#include "models/model_osc_waveform_producer.h"
#include "presenters/presenter_osc_main_area.h"
#include "core/ui_module.h"
#include "data/osc_data.h"
#include "lvgl.h"

lv_obj_t * osc_main_area;
lv_obj_t * cursor_slider[cursor_index_count][2];
lv_obj_t * cursor_line[cursor_index_count][2];
lv_obj_t * cursor_label[2][2];

const char cursor_label_text[2][2][3] = {
    {"AX", "AY"},
    {"BX", "BY"}
};

static  lv_point_precise_t p_grid[2][2] = {
    {{0, 0}, {0, WAVEFORM_HEIGHT}},
    {{0, 0}, {WAVEFORM_WIDTH, 0}},
};

lv_obj_t* view_create_osc_main_area(lv_obj_t *parent)
{
    // 创建波形显示区容器
    lv_obj_t *waveform_area = lv_obj_create(parent);
    lv_obj_set_size(waveform_area, WAVEFORM_WIDTH, WAVEFORM_HEIGHT);
    lv_obj_set_style_bg_opa(waveform_area, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(waveform_area, 0, 0);
    lv_obj_remove_flag(waveform_area, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(waveform_area, LV_ALIGN_TOP_LEFT, 0,0);
    lv_obj_set_style_pad_all(waveform_area, 0, 0);

    // 创建光标
    view_create_osc_main_area_cursor(waveform_area, CursorB, Y);
    view_create_osc_main_area_cursor(waveform_area, CursorB, X);
    view_create_osc_main_area_cursor(waveform_area, CursorA, Y);
    view_create_osc_main_area_cursor(waveform_area, CursorA, X);
    lv_obj_add_flag(cursor_line[CursorA][X], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(cursor_line[CursorB][X], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(cursor_line[CursorA][Y], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(cursor_line[CursorB][Y], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(cursor_label[CursorA][X], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(cursor_label[CursorB][X], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(cursor_label[CursorA][Y], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(cursor_label[CursorB][Y], LV_OBJ_FLAG_HIDDEN);
    return waveform_area;
}

void view_create_osc_main_area_cursor(lv_obj_t *parent, cursor_index_t cursor_index, axis_t axis)
{
    // 创建光标滑块
    cursor_slider[cursor_index][axis] = lv_slider_create(parent);


    lv_obj_add_flag(cursor_slider[cursor_index][axis], LV_OBJ_FLAG_ADV_HITTEST);
    lv_slider_set_value(cursor_slider[cursor_index][axis], 100, LV_ANIM_OFF);
    lv_obj_set_style_bg_opa(cursor_slider[cursor_index][axis], LV_OPA_TRANSP, LV_PART_MAIN); // 全透明
    lv_obj_set_style_bg_opa(cursor_slider[cursor_index][axis], LV_OPA_TRANSP, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(cursor_slider[cursor_index][axis], LV_OPA_TRANSP, LV_PART_KNOB);

    // 创建光标线
    cursor_line[cursor_index][axis] = lv_line_create(parent);
    //static lv_point_precise_t p_grid[] = {{0, 0}, {WAVEFORM_WIDTH, 0}};
    lv_obj_align(cursor_line[cursor_index][axis], LV_ALIGN_CENTER, 0,0);
    lv_line_set_points(cursor_line[cursor_index][axis], p_grid[axis], 2);
    lv_obj_set_style_line_width(cursor_line[cursor_index][axis], 2, 0);
    lv_obj_set_style_line_color(cursor_line[cursor_index][axis], lv_color_hex(0xFFFFFF), LV_PART_MAIN);
    if(axis == Y)
    {
        lv_obj_align(cursor_slider[cursor_index][axis], LV_ALIGN_RIGHT_MID, 0,0);
        lv_obj_set_size(cursor_slider[cursor_index][axis], 10, WAVEFORM_HEIGHT);
        lv_obj_set_style_pad_hor(cursor_slider[cursor_index][axis], 25, LV_PART_KNOB);
        lv_slider_set_range(cursor_slider[cursor_index][axis], 0, WAVEFORM_HEIGHT);
        if(cursor_index == CursorB)
        {
            lv_obj_set_style_line_dash_width(cursor_line[cursor_index][axis], 2, 0);
            lv_obj_set_style_line_dash_gap(cursor_line[cursor_index][axis], 4, 0);
        }
    }
    else
    {
        lv_obj_align(cursor_slider[cursor_index][axis], LV_ALIGN_TOP_MID, 0,0);
        lv_obj_set_size(cursor_slider[cursor_index][axis], WAVEFORM_WIDTH, 10);
        lv_obj_set_style_pad_ver(cursor_slider[cursor_index][axis], 25, LV_PART_KNOB);
        lv_slider_set_range(cursor_slider[cursor_index][axis], 0, WAVEFORM_WIDTH);
        if(cursor_index == CursorB)
        {
            lv_obj_set_style_line_dash_width(cursor_line[cursor_index][axis], 4, 0);
            lv_obj_set_style_line_dash_gap(cursor_line[cursor_index][axis], 2, 0);
        }
    }


    // 创建标标签
    cursor_label[cursor_index][axis] = lv_label_create(parent);
    const char *label_text = cursor_label_text[cursor_index][axis];
    lv_label_set_text(cursor_label[cursor_index][axis], label_text);
    lv_obj_align(cursor_label[cursor_index][axis], LV_ALIGN_CENTER, 0,0);
    lv_obj_set_style_text_color(cursor_label[cursor_index][axis], lv_color_hex(0xFFFFFF), LV_PART_MAIN);
}

void view_osc_main_area_init(lv_obj_t *screen)
{
    osc_main_area = view_create_osc_main_area(screen);
}

void view_update_osc_main_area(void)
{
    if (!osc_main_area) return;

    static uint32_t s_last_wave_version  = 0;
    static uint32_t s_last_state_version = 0;
    uint32_t wave_v  = osc_data_waveform_version();
    uint32_t state_v = osc_data_get_version();
    if (wave_v == s_last_wave_version && state_v == s_last_state_version) return;
    s_last_wave_version  = wave_v;
    s_last_state_version = state_v;

    lv_obj_invalidate(osc_main_area);
    lv_obj_align(cursor_label[CursorA][Y], LV_ALIGN_OUT_TOP_MID, WAVEFORM_WIDTH -20,WAVEFORM_HEIGHT - lv_slider_get_value(cursor_slider[CursorA][Y]) -20);
    lv_obj_align(cursor_line[CursorA][Y], LV_ALIGN_OUT_TOP_MID, 0, WAVEFORM_HEIGHT - lv_slider_get_value(cursor_slider[CursorA][Y]));
    lv_obj_align(cursor_label[CursorA][X], LV_ALIGN_OUT_LEFT_MID, lv_slider_get_value(cursor_slider[CursorA][X]) -20,0);
    lv_obj_align(cursor_line[CursorA][X], LV_ALIGN_OUT_LEFT_MID, lv_slider_get_value(cursor_slider[CursorA][X]), 0);
    lv_obj_align(cursor_label[CursorB][Y], LV_ALIGN_OUT_TOP_MID, WAVEFORM_WIDTH -20,WAVEFORM_HEIGHT - lv_slider_get_value(cursor_slider[CursorB][Y]) -20);
    lv_obj_align(cursor_line[CursorB][Y], LV_ALIGN_OUT_TOP_MID, 0, WAVEFORM_HEIGHT - lv_slider_get_value(cursor_slider[CursorB][Y]));
    lv_obj_align(cursor_label[CursorB][X], LV_ALIGN_OUT_LEFT_MID, lv_slider_get_value(cursor_slider[CursorB][X]) -20,0);
    lv_obj_align(cursor_line[CursorB][X], LV_ALIGN_OUT_LEFT_MID, lv_slider_get_value(cursor_slider[CursorB][X]), 0);
}

static void osc_main_area_init_cb(lv_obj_t *screen)
{
    osc_data_init_once();
    model_osc_waveform_producer_init();
    view_osc_main_area_init(screen);
}

static void osc_main_area_update_cb(void)
{
    model_osc_waveform_producer_update();
    view_update_osc_main_area();
}

UI_MODULE_REGISTER(osc_main_area) = {
    .name             = "osc_main_area",
    .init             = osc_main_area_init_cb,
    .update           = osc_main_area_update_cb,
    .event_init       = event_init_osc_main_area,
    .update_period_ms = 33,
};
