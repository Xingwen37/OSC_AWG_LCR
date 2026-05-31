#include "view_osc_wave_display.h"
#include "../common/ui_conf.h"
#include "../common/ui_osc_meta.h"
#include "../presenters/presenter_osc_wave_display.h"
#include "data/osc_data.h"
#include "data/osc_wave_source.h"
#include "core/ui_module.h"
#include "../models/model_osc_wave_display.h"
#include "lvgl.h"

extern void event_init_osc_wave_display(void);

lv_obj_t * osc_wave_area;
lv_obj_t * osc_grid_t_labels[OSC_GRID_X_STEPS - 1];
lv_obj_t * osc_grid_v_labels[OSC_GRID_Y_STEPS - 1];
lv_obj_t * osc_wave_line[UI_CH_COUNT];
lv_obj_t * osc_cursor_line[OSC_CURSOR_COUNT][OSC_AXIS_COUNT];
lv_obj_t * osc_cursor_label[OSC_CURSOR_COUNT][OSC_AXIS_COUNT];

/* grid 静态点表：line 端点一次性算好，运行期不再变 */
static lv_obj_t *s_grid_v_lines[OSC_GRID_X_STEPS + 1];
static lv_obj_t *s_grid_h_lines[OSC_GRID_Y_STEPS + 1];
static lv_point_precise_t s_grid_v_pts[OSC_GRID_X_STEPS + 1][2];
static lv_point_precise_t s_grid_h_pts[OSC_GRID_Y_STEPS + 1][2];

const char osc_cursor_label_text[OSC_CURSOR_COUNT][OSC_AXIS_COUNT][3] = {
    {"AX", "AY"},
    {"BX", "BY"}
};

static  lv_point_precise_t p_grid[OSC_AXIS_COUNT][2] = {
    {{0, 0}, {0, OSC_WAVE_AREA_H}},
    {{0, 0}, {OSC_WAVE_AREA_W, 0}},
};

/* 在 osc_wave_area 上创建网格线、时间/电压标签、两路波形 line。
 * 端点一次性算好；运行期 presenter 只刷 label 文本/颜色 + wave line set_points。 */
static void view_osc_wave_display_create_grid(lv_obj_t *parent)
{
    int x_step = OSC_WAVE_AREA_W / OSC_GRID_X_STEPS;
    int y_step = OSC_WAVE_AREA_H / OSC_GRID_Y_STEPS;

    /* 竖线 */
    for (int i = 0; i <= OSC_GRID_X_STEPS; i++) {
        int x = i * x_step;
        s_grid_v_pts[i][0].x = x; s_grid_v_pts[i][0].y = 0;
        s_grid_v_pts[i][1].x = x; s_grid_v_pts[i][1].y = OSC_WAVE_AREA_H;

        s_grid_v_lines[i] = lv_line_create(parent);
        lv_line_set_points(s_grid_v_lines[i], s_grid_v_pts[i], 2);
        lv_obj_set_style_line_width(s_grid_v_lines[i], 1, 0);
        lv_obj_set_style_line_color(s_grid_v_lines[i], lv_color_hex(UI_COLOR_BG_PANEL), 0);
        lv_obj_set_style_line_dash_width(s_grid_v_lines[i], 4, 0);
        lv_obj_set_style_line_dash_gap(s_grid_v_lines[i], 6, 0);
    }

    /* 横线 */
    for (int j = 0; j <= OSC_GRID_Y_STEPS; j++) {
        int y = j * y_step;
        s_grid_h_pts[j][0].x = 0;                 s_grid_h_pts[j][0].y = y;
        s_grid_h_pts[j][1].x = OSC_WAVE_AREA_W;   s_grid_h_pts[j][1].y = y;

        s_grid_h_lines[j] = lv_line_create(parent);
        lv_line_set_points(s_grid_h_lines[j], s_grid_h_pts[j], 2);
        lv_obj_set_style_line_width(s_grid_h_lines[j], 1, 0);
        lv_obj_set_style_line_color(s_grid_h_lines[j], lv_color_hex(UI_COLOR_BG_PANEL), 0);
        lv_obj_set_style_line_dash_width(s_grid_h_lines[j], 4, 0);
        lv_obj_set_style_line_dash_gap(s_grid_h_lines[j], 6, 0);
    }

    /* 时间标签：跳过两端，i = 1..STEPS-1 */
    for (int i = 1; i <= OSC_GRID_X_STEPS - 1; i++) {
        int x = i * x_step;
        osc_grid_t_labels[i - 1] = lv_label_create(parent);
        lv_label_set_text(osc_grid_t_labels[i - 1], "");
        lv_obj_set_style_text_color(osc_grid_t_labels[i - 1], lv_color_hex(0xFF9900), 0);
        lv_obj_set_pos(osc_grid_t_labels[i - 1], x - 30, OSC_WAVE_AREA_H - 25);
        lv_obj_set_size(osc_grid_t_labels[i - 1], 60, 20);
        lv_obj_set_style_text_align(osc_grid_t_labels[i - 1], LV_TEXT_ALIGN_CENTER, 0);
    }

    /* 电压标签：跳过两端，j = 1..STEPS-1 */
    for (int j = 1; j <= OSC_GRID_Y_STEPS - 1; j++) {
        int y = j * y_step;
        osc_grid_v_labels[j - 1] = lv_label_create(parent);
        lv_label_set_text(osc_grid_v_labels[j - 1], "");
        lv_obj_set_pos(osc_grid_v_labels[j - 1], OSC_WAVE_AREA_W - 80, y - 10);
        lv_obj_set_size(osc_grid_v_labels[j - 1], 75, 20);
        lv_obj_set_style_text_align(osc_grid_v_labels[j - 1], LV_TEXT_ALIGN_RIGHT, 0);
    }
}

static void view_osc_wave_display_create_wave_lines(lv_obj_t *parent)
{
    static const uint32_t ch_color[UI_CH_COUNT] = {
        UI_OSC_COLOR_CH1, UI_OSC_COLOR_CH2,
    };

    for (int ch = 0; ch < UI_CH_COUNT; ch++) {
        osc_wave_line[ch] = lv_line_create(parent);
        lv_obj_set_style_line_width(osc_wave_line[ch], 2, 0);
        lv_obj_set_style_line_color(osc_wave_line[ch], lv_color_hex(ch_color[ch]), 0);
        lv_obj_remove_flag(osc_wave_line[ch], LV_OBJ_FLAG_CLICKABLE);
    }
}

lv_obj_t* view_osc_wave_display_create(lv_obj_t *parent)
{
    /* 容器：自身做底色，承载 grid line/label + wave line + cursor */
    lv_obj_t *waveform_area = lv_obj_create(parent);
    lv_obj_set_size(waveform_area, OSC_WAVE_AREA_W, OSC_WAVE_AREA_H);
    lv_obj_set_style_bg_color(waveform_area, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_set_style_border_width(waveform_area, 0, 0);
    lv_obj_remove_flag(waveform_area, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(waveform_area, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_pad_all(waveform_area, 0, 0);

    /* 网格 + 标签：一次性建完，端点不再变 */
    view_osc_wave_display_create_grid(waveform_area);

    /* 两路波形 line：每帧由 presenter set_points */
    view_osc_wave_display_create_wave_lines(waveform_area);

    /* 光标：与上面所有平级挂在 waveform_area 上。创建顺序在最后，z-order 自动落顶。 */
    view_osc_wave_display_create_cursor(waveform_area, OSC_CURSOR_B, OSC_AXIS_Y);
    view_osc_wave_display_create_cursor(waveform_area, OSC_CURSOR_B, OSC_AXIS_X);
    view_osc_wave_display_create_cursor(waveform_area, OSC_CURSOR_A, OSC_AXIS_Y);
    view_osc_wave_display_create_cursor(waveform_area, OSC_CURSOR_A, OSC_AXIS_X);

    lv_obj_add_flag(osc_cursor_line[OSC_CURSOR_A][OSC_AXIS_X],  LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_line[OSC_CURSOR_B][OSC_AXIS_X],  LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_line[OSC_CURSOR_A][OSC_AXIS_Y],  LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_line[OSC_CURSOR_B][OSC_AXIS_Y],  LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_label[OSC_CURSOR_A][OSC_AXIS_X], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_label[OSC_CURSOR_B][OSC_AXIS_X], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_label[OSC_CURSOR_A][OSC_AXIS_Y], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_label[OSC_CURSOR_B][OSC_AXIS_Y], LV_OBJ_FLAG_HIDDEN);

    /* 初始位置（旧 slider 默认 value=100，几何 align 与之等价） */
    const int x_default = 100;
    const int y_default_from_bottom = 100;
    for (int ci = 0; ci < OSC_CURSOR_COUNT; ci++) {
        lv_obj_align(osc_cursor_line[ci][OSC_AXIS_X],  LV_ALIGN_OUT_LEFT_MID, x_default,      0);
        lv_obj_align(osc_cursor_label[ci][OSC_AXIS_X], LV_ALIGN_OUT_LEFT_MID, x_default - 20, 0);
        lv_obj_align(osc_cursor_line[ci][OSC_AXIS_Y],  LV_ALIGN_OUT_TOP_MID,  0,                   OSC_WAVE_AREA_H - y_default_from_bottom);
        lv_obj_align(osc_cursor_label[ci][OSC_AXIS_Y], LV_ALIGN_OUT_TOP_MID,  OSC_WAVE_AREA_W - 20, OSC_WAVE_AREA_H - y_default_from_bottom - 20);
    }

    return waveform_area;
}

void view_osc_wave_display_create_cursor(lv_obj_t *parent, osc_cursor_t cursor_index, osc_axis_t axis)
{
    /* 创建光标线（修法 B：line 自己作为可拖对象，无 slider） */
    osc_cursor_line[cursor_index][axis] = lv_line_create(parent);
    lv_obj_align(osc_cursor_line[cursor_index][axis], LV_ALIGN_CENTER, 0, 0);
    lv_line_set_points(osc_cursor_line[cursor_index][axis], p_grid[axis], 2);
    lv_obj_set_style_line_width(osc_cursor_line[cursor_index][axis], 2, 0);
    lv_obj_set_style_line_color(osc_cursor_line[cursor_index][axis], lv_color_hex(0xFFFFFF), LV_PART_MAIN);

    /* 启用拖动交互：CLICKABLE 让 line 接受指针事件；ext_click_area 把 click_area
     * 四方向各扩 10 px（line 视觉宽 2 px，必须靠 ext padding 才能拖动）。 */
    lv_obj_add_flag(osc_cursor_line[cursor_index][axis], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(osc_cursor_line[cursor_index][axis], 10);

    /* B 线虚线样式保持不变 */
    if (axis == OSC_AXIS_Y) {
        if (cursor_index == OSC_CURSOR_B) {
            lv_obj_set_style_line_dash_width(osc_cursor_line[cursor_index][axis], 2, 0);
            lv_obj_set_style_line_dash_gap(osc_cursor_line[cursor_index][axis],   4, 0);
        }
    } else {
        if (cursor_index == OSC_CURSOR_B) {
            lv_obj_set_style_line_dash_width(osc_cursor_line[cursor_index][axis], 4, 0);
            lv_obj_set_style_line_dash_gap(osc_cursor_line[cursor_index][axis],   2, 0);
        }
    }

    /* 创建标签 */
    osc_cursor_label[cursor_index][axis] = lv_label_create(parent);
    const char *label_text = osc_cursor_label_text[cursor_index][axis];
    lv_label_set_text(osc_cursor_label[cursor_index][axis], label_text);
    lv_obj_align(osc_cursor_label[cursor_index][axis], LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_text_color(osc_cursor_label[cursor_index][axis], lv_color_hex(0xFFFFFF), LV_PART_MAIN);
}

void view_osc_wave_display_init(lv_obj_t *screen)
{
    osc_wave_area = view_osc_wave_display_create(screen);
}

void view_osc_wave_display_update(void)
{
    if (!osc_wave_area) return;

    static uint32_t s_last_param_v  = 0;
    static uint32_t s_last_sel_v    = 0;
    static uint32_t s_last_pixels_v = 0;

    /* grid 标签依赖 wave_param（scale/offset）+ selection（电压标签颜色） */
    uint32_t v_param = osc_data_get_group_version(OSC_GROUP_WAVE_PARAM);
    uint32_t v_sel   = osc_data_get_group_version(OSC_GROUP_SELECTION);
    bool param_changed = (v_param != s_last_param_v || v_sel != s_last_sel_v);
    if (param_changed) {
        s_last_param_v = v_param;
        s_last_sel_v   = v_sel;
        presenter_osc_grid_redraw();
    }

    /* wave 重画触发条件:
     *   - 数据本身变了(s_wave_version 自增,ADC commit / TEST 首次 commit / 模式切换)
     *   - 或者 voltage_scale/time_scale/voltage_offset 等映射参数变了
     *     —— 数据没变但 y 映射变了,点位也要重算
     * TEST 模式数据冻结后,后者是大部分情形下唯一的 redraw 触发源. */
    uint32_t v_pixels = osc_data_waveform_version();
    bool pixels_changed = (v_pixels != s_last_pixels_v);
    if (pixels_changed || param_changed) {
        s_last_pixels_v = v_pixels;
        presenter_osc_wave_redraw();
    }
}

/* ---------- ui_kernel 模块注册（30 Hz 重绘） ---------- */
static void osc_wave_display_init_cb(lv_obj_t *screen)
{
    osc_data_init_once();
    osc_wave_source_init();
    model_osc_wave_display_init();
    view_osc_wave_display_init(screen);
    presenter_osc_grid_redraw();   /* 首屏刷一次 grid 标签，避免初始空白 */
}

static void osc_wave_display_update_cb(void)
{
    osc_wave_source_tick();
    view_osc_wave_display_update();
}

UI_MODULE_REGISTER(osc_wave_area) = {
    .name = "osc_wave_area",
    .init = osc_wave_display_init_cb,
    .update = osc_wave_display_update_cb,
    .event_init = event_init_osc_wave_display,
    .update_period_ms = 33,
};
