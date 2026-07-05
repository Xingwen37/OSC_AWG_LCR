#include "view_osc_wave_display.h"
#include "../common/ui_conf.h"
#include "../common/ui_geom.h"
#include "../common/ui_osc_meta.h"
#include "../presenters/presenter_osc_wave_display.h"
#include "data/osc_data.h"
#include "data/osc_measure_calc.h"
#include "data/osc_wave_source.h"
#include "core/ui_module.h"
#include "../models/model_osc_wave_display.h"
#include "views/view_measure_result_strip.h"
#include "lvgl.h"
#include <stdint.h>
#include <stdio.h>

extern void event_init_osc_wave_display(void);

lv_obj_t * osc_wave_area;
lv_obj_t * osc_grid_t_labels[OSC_GRID_X_STEPS - 1];
lv_obj_t * osc_grid_v_labels[OSC_GRID_Y_STEPS - 1];
lv_obj_t * osc_wave_canvas;
lv_obj_t * osc_cursor_layer;
lv_obj_t * osc_cursor_line[OSC_CURSOR_COUNT][OSC_AXIS_COUNT];
lv_obj_t * osc_cursor_label[OSC_CURSOR_COUNT][OSC_AXIS_COUNT];
lv_obj_t * osc_cursor_hitbox[OSC_CURSOR_COUNT][OSC_AXIS_COUNT];

extern volatile uint32_t g_lvgl_last_fps;
extern volatile uint32_t g_lvgl_last_flushes_per_s;
extern volatile uint32_t g_lvgl_last_pixels_per_s;
extern volatile uint32_t g_awg_config_modal_update_count;
extern volatile uint32_t g_awg_config_modal_updates_per_s;
extern volatile uint32_t g_osc_wave_redraw_count;
extern volatile uint32_t g_osc_wave_redraws_per_s;

#define OSC_MEAS_RESULTS_H 48
#define OSC_PLOT_H_WITH_RESULTS (OSC_WAVE_AREA_H - OSC_MEAS_RESULTS_H)

static int s_plot_height = OSC_WAVE_AREA_H;
static bool s_results_visible = false;
static lv_obj_t *s_perf_label;
static bool s_cursor_requested_visible;
static uint32_t s_cursor_blockers;
static LV_ATTRIBUTE_LARGE_RAM_ARRAY uint16_t s_wave_canvas_buf[OSC_WAVE_AREA_W * OSC_WAVE_AREA_H];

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

static bool osc_measure_results_should_show(const osc_state_t *state)
{
    (void)state;
    return view_measure_result_strip_has_any_visible_items();
}

int view_osc_wave_display_get_plot_height(void)
{
    return s_plot_height;
}

bool view_osc_wave_display_results_visible(void)
{
    return s_results_visible;
}

static void format_measure_value(char *buffer, size_t length, ui_meas_type_t type, float value)
{
    float abs_value = value < 0.0f ? -value : value;
    if (type == UI_MEAS_TYPE_PCT) {
        snprintf(buffer, length, "%.1f%%", value);
    } else if (type == UI_MEAS_TYPE_FREQ) {
        if (abs_value >= 1000000.0f) snprintf(buffer, length, "%.3g MHz", value / 1000000.0f);
        else if (abs_value >= 1000.0f) snprintf(buffer, length, "%.3g kHz", value / 1000.0f);
        else snprintf(buffer, length, "%.3g Hz", value);
    } else if (type == UI_MEAS_TYPE_TIME) {
        if (abs_value >= 1.0f) snprintf(buffer, length, "%.3g s", value);
        else if (abs_value >= 0.001f) snprintf(buffer, length, "%.3g ms", value * 1000.0f);
        else if (abs_value >= 0.000001f) snprintf(buffer, length, "%.3g us", value * 1000000.0f);
        else if (abs_value > 0.0f) snprintf(buffer, length, "%.3g ns", value * 1000000000.0f);
        else snprintf(buffer, length, "0 s");
    } else if (type == UI_MEAS_TYPE_VOLT) {
        if (abs_value >= 1.0f) snprintf(buffer, length, "%.3g V", value);
        else if (abs_value >= 0.001f) snprintf(buffer, length, "%.3g mV", value * 1000.0f);
        else if (abs_value > 0.0f) snprintf(buffer, length, "%.3g uV", value * 1000000.0f);
        else snprintf(buffer, length, "0 V");
    } else {
        snprintf(buffer, length, "%.3g", value);
    }
}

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

static void view_osc_wave_display_create_wave_canvas(lv_obj_t *parent)
{
    osc_wave_canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(osc_wave_canvas, s_wave_canvas_buf,
                         OSC_WAVE_AREA_W, OSC_WAVE_AREA_H,
                         LV_COLOR_FORMAT_RGB565);
    lv_canvas_fill_bg(osc_wave_canvas, lv_color_hex(UI_COLOR_BG_MAIN), LV_OPA_COVER);
    lv_obj_set_pos(osc_wave_canvas, 0, 0);
    lv_obj_set_size(osc_wave_canvas, OSC_WAVE_AREA_W, OSC_WAVE_AREA_H);
    lv_obj_remove_flag(osc_wave_canvas, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(osc_wave_canvas, LV_OBJ_FLAG_CLICKABLE);
}

static void view_osc_wave_display_create_measure_results(lv_obj_t *parent)
{
    view_measure_result_strip_init(parent);
}

static lv_obj_t *view_osc_wave_display_create_cursor_layer(lv_obj_t *parent)
{
    (void)parent;
    if (osc_cursor_layer) return osc_cursor_layer;

    osc_cursor_layer = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(osc_cursor_layer);
    lv_obj_set_pos(osc_cursor_layer, 0, 0);
    lv_obj_set_size(osc_cursor_layer, OSC_WAVE_AREA_W, OSC_WAVE_AREA_H);
    lv_obj_set_style_bg_opa(osc_cursor_layer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(osc_cursor_layer, 0, 0);
    lv_obj_set_style_pad_all(osc_cursor_layer, 0, 0);
    lv_obj_remove_flag(osc_cursor_layer, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(osc_cursor_layer, LV_OBJ_FLAG_CLICKABLE);
    return osc_cursor_layer;
}

static void view_osc_wave_display_create_perf_label(lv_obj_t *parent)
{
    if (!parent || s_perf_label) return;

    s_perf_label = lv_label_create(lv_layer_top());
    lv_label_set_text(s_perf_label, "FPS --");
    lv_obj_set_pos(s_perf_label, 6, 4);
    lv_obj_set_size(s_perf_label, 250, 18);
    lv_obj_set_style_bg_color(s_perf_label, lv_color_hex(0x05090B), 0);
    lv_obj_set_style_bg_opa(s_perf_label, 190, 0);
    lv_obj_set_style_pad_left(s_perf_label, 4, 0);
    lv_obj_set_style_pad_right(s_perf_label, 4, 0);
    lv_obj_set_style_pad_top(s_perf_label, 1, 0);
    lv_obj_set_style_pad_bottom(s_perf_label, 1, 0);
    lv_obj_set_style_text_font(s_perf_label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(s_perf_label, lv_color_hex(0xDCEEF5), 0);
    lv_label_set_long_mode(s_perf_label, LV_LABEL_LONG_CLIP);
    lv_obj_remove_flag(s_perf_label, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(s_perf_label, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_move_foreground(s_perf_label);
}

static void view_osc_wave_display_update_perf_label(void)
{
    if (!s_perf_label) return;

    static uint32_t s_last_tick;
    static uint32_t s_last_awg_updates;
    static uint32_t s_last_osc_redraws;
    uint32_t now = lv_tick_get();
    if (s_last_tick != 0 && now - s_last_tick < 1000U) return;
    uint32_t elapsed = s_last_tick == 0 ? 1000U : now - s_last_tick;
    s_last_tick = now;

    uint32_t awg_updates = g_awg_config_modal_update_count;
    uint32_t osc_redraws = g_osc_wave_redraw_count;
    uint32_t awg_per_s = ((awg_updates - s_last_awg_updates) * 1000U) / elapsed;
    uint32_t osc_per_s = ((osc_redraws - s_last_osc_redraws) * 1000U) / elapsed;
    s_last_awg_updates = awg_updates;
    s_last_osc_redraws = osc_redraws;

    char text[64];
    snprintf(text, sizeof(text), "FPS %lu F %lu P %lu AWG %lu OSC %lu",
             (unsigned long)g_lvgl_last_fps,
             (unsigned long)g_lvgl_last_flushes_per_s,
             (unsigned long)(g_lvgl_last_pixels_per_s / 1000U),
             (unsigned long)awg_per_s,
             (unsigned long)osc_per_s);
    lv_label_set_text(s_perf_label, text);
    lv_obj_move_foreground(s_perf_label);
}

static void view_osc_wave_display_update_measure_results(const osc_state_t *state)
{
    ui_measure_result_item_t items[UI_MEASURE_RESULT_STRIP_MAX_ITEMS];
    char names[UI_MEASURE_RESULT_STRIP_MAX_ITEMS][32];
    char values[UI_MEASURE_RESULT_STRIP_MAX_ITEMS][32];
    uint16_t count = 0;
    for (int ch = 0; ch < UI_CH_COUNT; ch++) {
        uint32_t color = ch == UI_CH_1 ? UI_OSC_COLOR_CH1 : UI_OSC_COLOR_CH2;
        for (int i = 0; i < OSC_MEAS_BTN_COUNT; i++) {
            if (count >= UI_MEASURE_RESULT_STRIP_MAX_ITEMS) break;
            bool visible = (state->meas_types[ch] & OSC_MEAS_META[i].mask) != 0;
            if (!visible) continue;

            snprintf(names[count], sizeof(names[count]), "CH%d %s", ch + 1, OSC_MEAS_META[i].name);
            format_measure_value(values[count], sizeof(values[count]),
                                 OSC_MEAS_META[i].measure_type,
                                 state->meas_value[ch][i]);
            items[count].name = names[count];
            items[count].value = values[count];
            items[count].color = color;
            items[count].visible = true;
            count++;
        }
    }
    view_measure_result_strip_set_source_items(UI_MEASURE_SOURCE_OSC, items, count);
}

void view_osc_wave_display_sync_layout(void)
{
    if (!osc_wave_area) return;

    /* Cursor objects live on lv_layer_top(), so their parent coordinate system
     * is the screen rather than osc_wave_area. Keep the overlay origin aligned
     * with the waveform's absolute position before applying local cursor pixels. */
    lv_obj_update_layout(osc_wave_area);
    if (osc_cursor_layer) {
        lv_area_t wave_area;
        lv_obj_get_coords(osc_wave_area, &wave_area);
        lv_obj_set_pos(osc_cursor_layer, wave_area.x1, wave_area.y1);
        lv_obj_set_size(osc_cursor_layer, OSC_WAVE_AREA_W, OSC_WAVE_AREA_H);
    }

    osc_state_t state;
    osc_data_snapshot(&state);
    view_osc_wave_display_update_measure_results(&state);
    bool show_results = osc_measure_results_should_show(&state);
    s_results_visible = show_results;
    s_plot_height = show_results ? OSC_PLOT_H_WITH_RESULTS : OSC_WAVE_AREA_H;

    int x_step = OSC_WAVE_AREA_W / OSC_GRID_X_STEPS;
    int y_step = s_plot_height / OSC_GRID_Y_STEPS;
    for (int i = 0; i <= OSC_GRID_X_STEPS; i++) {
        int x = i * x_step;
        s_grid_v_pts[i][0].x = x;
        s_grid_v_pts[i][0].y = 0;
        s_grid_v_pts[i][1].x = x;
        s_grid_v_pts[i][1].y = s_plot_height;
        lv_line_set_points(s_grid_v_lines[i], s_grid_v_pts[i], 2);
    }
    for (int j = 0; j <= OSC_GRID_Y_STEPS; j++) {
        int y = j * y_step;
        s_grid_h_pts[j][0].x = 0;
        s_grid_h_pts[j][0].y = y;
        s_grid_h_pts[j][1].x = OSC_WAVE_AREA_W;
        s_grid_h_pts[j][1].y = y;
        lv_line_set_points(s_grid_h_lines[j], s_grid_h_pts[j], 2);
    }
    for (int i = 1; i <= OSC_GRID_X_STEPS - 1; i++) {
        int x = i * x_step;
        lv_obj_set_pos(osc_grid_t_labels[i - 1], x - 30, s_plot_height - 25);
    }
    for (int j = 1; j <= OSC_GRID_Y_STEPS - 1; j++) {
        int y = j * y_step;
        lv_obj_set_pos(osc_grid_v_labels[j - 1], OSC_WAVE_AREA_W - 80, y - 10);
    }

    p_grid[OSC_AXIS_X][0].x = 0;
    p_grid[OSC_AXIS_X][0].y = 0;
    p_grid[OSC_AXIS_X][1].x = 0;
    p_grid[OSC_AXIS_X][1].y = s_plot_height;
    p_grid[OSC_AXIS_Y][0].x = 0;
    p_grid[OSC_AXIS_Y][0].y = 0;
    p_grid[OSC_AXIS_Y][1].x = OSC_WAVE_AREA_W;
    p_grid[OSC_AXIS_Y][1].y = 0;

    for (int ci = 0; ci < OSC_CURSOR_COUNT; ci++) {
        for (int ax = 0; ax < OSC_AXIS_COUNT; ax++) {
            if (!osc_cursor_line[ci][ax]) continue;
            int pixel = presenter_osc_cursor_get_pixel((osc_cursor_t)ci, (osc_axis_t)ax);
            presenter_osc_cursor_move_to_pixel((osc_cursor_t)ci, (osc_axis_t)ax, pixel);
        }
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

    view_osc_wave_display_create_wave_canvas(waveform_area);

    /* 网格 + 标签：一次性建完，端点不再变 */
    view_osc_wave_display_create_grid(waveform_area);

    /* 光标：与上面所有平级挂在 waveform_area 上。创建顺序在最后，z-order 自动落顶。 */
    view_osc_wave_display_create_measure_results(waveform_area);

    lv_obj_t *cursor_layer = view_osc_wave_display_create_cursor_layer(waveform_area);
    view_osc_wave_display_create_cursor(cursor_layer, OSC_CURSOR_B, OSC_AXIS_Y);
    view_osc_wave_display_create_cursor(cursor_layer, OSC_CURSOR_B, OSC_AXIS_X);
    view_osc_wave_display_create_cursor(cursor_layer, OSC_CURSOR_A, OSC_AXIS_Y);
    view_osc_wave_display_create_cursor(cursor_layer, OSC_CURSOR_A, OSC_AXIS_X);

    lv_obj_add_flag(osc_cursor_line[OSC_CURSOR_A][OSC_AXIS_X],  LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_line[OSC_CURSOR_B][OSC_AXIS_X],  LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_line[OSC_CURSOR_A][OSC_AXIS_Y],  LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_line[OSC_CURSOR_B][OSC_AXIS_Y],  LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_label[OSC_CURSOR_A][OSC_AXIS_X], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_label[OSC_CURSOR_B][OSC_AXIS_X], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_label[OSC_CURSOR_A][OSC_AXIS_Y], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_label[OSC_CURSOR_B][OSC_AXIS_Y], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_hitbox[OSC_CURSOR_A][OSC_AXIS_X], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_hitbox[OSC_CURSOR_B][OSC_AXIS_X], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_hitbox[OSC_CURSOR_A][OSC_AXIS_Y], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(osc_cursor_hitbox[OSC_CURSOR_B][OSC_AXIS_Y], LV_OBJ_FLAG_HIDDEN);

    /* Apply the presenter-owned cursor positions once after all objects exist. */
    view_osc_wave_display_create_perf_label(waveform_area);
    view_osc_wave_display_sync_layout();

    return waveform_area;
}

void view_osc_wave_display_create_cursor(lv_obj_t *parent, osc_cursor_t cursor_index, osc_axis_t axis)
{
    /* 创建光标线（修法 B：line 自己作为可拖对象，无 slider） */
    osc_cursor_line[cursor_index][axis] = lv_obj_create(parent);
    lv_obj_remove_style_all(osc_cursor_line[cursor_index][axis]);
    lv_obj_align(osc_cursor_line[cursor_index][axis], LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_bg_color(osc_cursor_line[cursor_index][axis], lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_bg_opa(osc_cursor_line[cursor_index][axis], LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(osc_cursor_line[cursor_index][axis], 0, 0);
    lv_obj_set_style_pad_all(osc_cursor_line[cursor_index][axis], 0, 0);
    lv_obj_remove_flag(osc_cursor_line[cursor_index][axis], LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(osc_cursor_line[cursor_index][axis], LV_OBJ_FLAG_CLICKABLE);

    /* 启用拖动交互：CLICKABLE 让 line 接受指针事件；ext_click_area 把 click_area
     * 四方向各扩 10 px（line 视觉宽 2 px，必须靠 ext padding 才能拖动）。 */
    /* B 线虚线样式保持不变 */
    /* 创建标签 */
    osc_cursor_label[cursor_index][axis] = lv_label_create(parent);
    const char *label_text = osc_cursor_label_text[cursor_index][axis];
    lv_label_set_text(osc_cursor_label[cursor_index][axis], label_text);
    lv_obj_set_size(osc_cursor_label[cursor_index][axis], 28, 18);
    lv_obj_align(osc_cursor_label[cursor_index][axis], LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_text_color(osc_cursor_label[cursor_index][axis], lv_color_hex(0xFFFFFF), LV_PART_MAIN);
    lv_obj_set_style_bg_color(osc_cursor_label[cursor_index][axis], lv_color_hex(0x10151A), 0);
    lv_obj_set_style_bg_opa(osc_cursor_label[cursor_index][axis], LV_OPA_COVER, 0);
    lv_obj_set_style_pad_left(osc_cursor_label[cursor_index][axis], 2, 0);
    lv_obj_set_style_pad_right(osc_cursor_label[cursor_index][axis], 2, 0);
    lv_obj_remove_flag(osc_cursor_label[cursor_index][axis], LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(osc_cursor_label[cursor_index][axis], LV_OBJ_FLAG_CLICKABLE);

    osc_cursor_hitbox[cursor_index][axis] = lv_obj_create(parent);
    lv_obj_remove_style_all(osc_cursor_hitbox[cursor_index][axis]);
    lv_obj_align(osc_cursor_hitbox[cursor_index][axis], LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_bg_opa(osc_cursor_hitbox[cursor_index][axis], LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(osc_cursor_hitbox[cursor_index][axis], 0, 0);
    lv_obj_set_style_pad_all(osc_cursor_hitbox[cursor_index][axis], 0, 0);
    lv_obj_remove_flag(osc_cursor_hitbox[cursor_index][axis], LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(osc_cursor_hitbox[cursor_index][axis], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_move_foreground(osc_cursor_hitbox[cursor_index][axis]);
}

static void apply_cursor_visibility(void)
{
    bool visible = s_cursor_requested_visible && s_cursor_blockers == 0U;
    lv_obj_t *items[] = {
        osc_cursor_line[OSC_CURSOR_A][OSC_AXIS_X],
        osc_cursor_line[OSC_CURSOR_B][OSC_AXIS_X],
        osc_cursor_line[OSC_CURSOR_A][OSC_AXIS_Y],
        osc_cursor_line[OSC_CURSOR_B][OSC_AXIS_Y],
        osc_cursor_label[OSC_CURSOR_A][OSC_AXIS_X],
        osc_cursor_label[OSC_CURSOR_B][OSC_AXIS_X],
        osc_cursor_label[OSC_CURSOR_A][OSC_AXIS_Y],
        osc_cursor_label[OSC_CURSOR_B][OSC_AXIS_Y],
        osc_cursor_hitbox[OSC_CURSOR_A][OSC_AXIS_X],
        osc_cursor_hitbox[OSC_CURSOR_B][OSC_AXIS_X],
        osc_cursor_hitbox[OSC_CURSOR_A][OSC_AXIS_Y],
        osc_cursor_hitbox[OSC_CURSOR_B][OSC_AXIS_Y],
    };

    if (osc_cursor_layer) {
        if (visible) {
            lv_obj_remove_flag(osc_cursor_layer, LV_OBJ_FLAG_HIDDEN);
            lv_obj_move_foreground(osc_cursor_layer);
        } else {
            lv_obj_add_flag(osc_cursor_layer, LV_OBJ_FLAG_HIDDEN);
        }
    }

    for (uint32_t i = 0; i < sizeof(items) / sizeof(items[0]); i++) {
        if (!items[i]) continue;
        if (visible) lv_obj_remove_flag(items[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(items[i], LV_OBJ_FLAG_HIDDEN);
    }

    if (!visible) return;

    for (int ci = 0; ci < OSC_CURSOR_COUNT; ci++) {
        for (int ax = 0; ax < OSC_AXIS_COUNT; ax++) {
            int pixel = presenter_osc_cursor_get_pixel((osc_cursor_t)ci, (osc_axis_t)ax);
            presenter_osc_cursor_move_to_pixel((osc_cursor_t)ci, (osc_axis_t)ax, pixel);
        }
    }

    if (osc_cursor_layer) {
        lv_obj_invalidate(osc_cursor_layer);
    }
}

void view_osc_wave_display_set_cursor_visible(bool visible)
{
    s_cursor_requested_visible = visible;
    apply_cursor_visibility();
}

void view_osc_wave_display_set_cursor_blocker(osc_cursor_blocker_t blocker, bool blocked)
{
    if (blocked) s_cursor_blockers |= (uint32_t)blocker;
    else s_cursor_blockers &= ~(uint32_t)blocker;
    apply_cursor_visibility();
}

void view_osc_wave_display_init(lv_obj_t *screen)
{
    osc_wave_area = view_osc_wave_display_create(screen);
}

void view_osc_wave_display_update(void)
{
    if (!osc_wave_area) return;

    view_osc_wave_display_update_perf_label();
    osc_measure_calc_update_if_needed();

    static uint32_t s_last_param_v  = 0;
    static uint32_t s_last_sel_v    = 0;
    static uint32_t s_last_meas_v   = 0;
    static uint32_t s_last_pixels_v = 0;

    /* grid 标签依赖 wave_param（scale/offset）+ selection（电压标签颜色） */
    uint32_t v_param = osc_data_get_group_version(OSC_GROUP_WAVE_PARAM);
    uint32_t v_sel   = osc_data_get_group_version(OSC_GROUP_SELECTION);
    uint32_t v_meas  = osc_data_get_group_version(OSC_GROUP_MEAS);
    bool meas_changed = v_meas != s_last_meas_v;
    bool param_changed = (v_param != s_last_param_v || v_sel != s_last_sel_v || meas_changed);
    if (param_changed) {
        s_last_param_v = v_param;
        s_last_sel_v   = v_sel;
        s_last_meas_v  = v_meas;
        if (meas_changed) view_osc_wave_display_sync_layout();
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
