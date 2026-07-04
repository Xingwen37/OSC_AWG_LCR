#include "presenter_osc_wave_display.h"
#include "../models/model_osc_wave_display.h"
#include "../views/view_osc_wave_display.h"
#include "data/osc_data.h"
#include "common/ui_geom.h"
#include "common/ui_conf.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* 每通道一份 line 点表，每帧 set_points 触发 LVGL dirty。
 * 2 × 590 × sizeof(lv_point_precise_t) ≈ 9.2 KB（替代原 ~1.6 MB 的双 canvas）。 */
#define OSC_WAVE_RENDER_POINTS 160

/* LVGL v9 splits long lv_line objects into many draw tasks. Keep the wave
 * stretched over the full plot width, but cap point count to keep draw task
 * dependency checks from dominating the GUI thread. */
static lv_point_precise_t s_wave_pts[UI_CH_COUNT][OSC_WAVE_RENDER_POINTS];

#define OSC_CURSOR_HITBOX_THICKNESS 44
#define OSC_CURSOR_LINE_THICKNESS 2
#define OSC_CURSOR_LABEL_GAP 4
#define OSC_CURSOR_TOUCH_CAPTURE_PX 96

volatile uint32_t g_osc_cursor_drag_event_count;
volatile uint32_t g_osc_cursor_drag_no_indev_count;
volatile uint32_t g_osc_cursor_wave_area_press_count;
volatile uint32_t g_osc_cursor_wave_area_no_pick_count;
volatile uint32_t g_osc_cursor_drag_last_cursor;
volatile uint32_t g_osc_cursor_drag_last_axis;
volatile int32_t  g_osc_cursor_drag_last_x;
volatile int32_t  g_osc_cursor_drag_last_y;
volatile int32_t  g_osc_cursor_drag_last_pixel;
volatile uint32_t g_osc_wave_redraw_count;
volatile uint32_t g_osc_wave_redraws_per_s;

static bool s_cursor_drag_active;
static osc_cursor_t s_cursor_drag_cursor;
static osc_axis_t s_cursor_drag_axis;
static bool s_cursor_pixel_inited;
static int s_cursor_pixel[OSC_CURSOR_COUNT][OSC_AXIS_COUNT];

static void cursor_pixel_init_once(void)
{
    if (s_cursor_pixel_inited) return;
    s_cursor_pixel_inited = true;
    s_cursor_pixel[OSC_CURSOR_A][OSC_AXIS_X] = OSC_WAVE_AREA_W / 3;
    s_cursor_pixel[OSC_CURSOR_B][OSC_AXIS_X] = (OSC_WAVE_AREA_W * 2) / 3;
    s_cursor_pixel[OSC_CURSOR_A][OSC_AXIS_Y] = OSC_WAVE_AREA_H / 3;
    s_cursor_pixel[OSC_CURSOR_B][OSC_AXIS_Y] = (OSC_WAVE_AREA_H * 2) / 3;
}

static void perf_note_wave_redraw(void)
{
    static uint32_t s_window_start_ms;
    static uint32_t s_window_redraws;

    uint32_t now = lv_tick_get();
    if (s_window_start_ms == 0U) s_window_start_ms = now;
    s_window_redraws++;
    g_osc_wave_redraw_count++;

    uint32_t elapsed = now - s_window_start_ms;
    if (elapsed >= 1000U) {
        g_osc_wave_redraws_per_s = (s_window_redraws * 1000U) / elapsed;
        s_window_start_ms = now;
        s_window_redraws = 0U;
    }
}

/* 算单通道波形点：与原 draw_osc_wave_channel 的下标/电压/Y 映射 1:1 一致 */
static void compute_osc_wave_points(lv_point_precise_t *pts, const uint8_t *data, uint32_t len,
                                    int point_count, int width, int height, float time_scale,
                                    float voltage_scale, float voltage_offset)
{
    if (point_count < 2) return;

    if (!data || len < 2) {
        for (int i = 0; i < point_count; i++) {
            pts[i].x = (lv_value_precise_t)((i * (width - 1)) / (point_count - 1));
            pts[i].y = height / 2;
        }
        return;
    }

    float display_len = (len < OSC_DISPLAY_DATA_LEN) ? (float)len : (float)OSC_DISPLAY_DATA_LEN;
    uint32_t data_center = len / 2U;
    float height_half = height / 2.0f;
    float height_div_10 = height / 10.0f;
    float width_float = (float)width;
    float scale_factor = display_len * time_scale;

    for (int i = 0; i < point_count; i++) {
        int x = (i * (width - 1)) / (point_count - 1);
        float center_offset = (float)(x - width / 2) / width_float;
        uint32_t idx = (uint32_t)((center_offset * scale_factor) + data_center);
        if (idx >= len) idx = len - 1;

        /* 0..255 线性映射到 -5V..+5V（10/255 ≈ 0.039215686） */
        float voltage = (float)(data[idx] * 0.039215686f - 5.0f);
        float v_per_div = voltage_scale == 0.0f ? 1.0f : voltage_scale;
        float y = height_half - ((voltage + voltage_offset) / v_per_div) * height_div_10;

        pts[i].x = (lv_value_precise_t)x;
        pts[i].y = (lv_value_precise_t)y;
    }
}

void presenter_osc_grid_redraw(void)
{
    if (!osc_wave_area) return;

    osc_state_t st;
    osc_data_snapshot(&st);

    int width  = OSC_WAVE_AREA_W;
    int height = view_osc_wave_display_get_plot_height();
    int x_step = width / OSC_GRID_X_STEPS;
    int y_step = height / OSC_GRID_Y_STEPS;
    int width_half  = width / 2;
    int height_half = height / 2;
    float width_float  = (float)width;
    float height_float = (float)height;

    /* 时间标签：跟原 grid_canvas 上的 snprintf("%.1fms", time) 一致 */
    float time_range = 10.0f / st.time_scale;
    for (int i = 1; i <= OSC_GRID_X_STEPS - 1; i++) {
        int x = i * x_step;
        float t = (float)(x - width_half) / width_float * time_range + st.time_offset;
        char text[24];
        snprintf(text, sizeof(text), "%.1fms", t);
        lv_label_set_text(osc_grid_t_labels[i - 1], text);
    }

    /* 电压标签：基于 selected_channel，颜色按通道染色 */
    ui_channel_t sel = st.selected_channel;
    float voltage_scale  = (sel < UI_CH_COUNT) ? st.voltage_scale[sel]  : 1.0f;
    float voltage_offset = (sel < UI_CH_COUNT) ? st.voltage_offset[sel] : 0.0f;
    uint32_t channel_color;
    if (sel == UI_CH_NONE) channel_color = UI_COLOR_BTN_DIM;
    else channel_color = (sel == UI_CH_1) ? UI_OSC_COLOR_CH1 : UI_OSC_COLOR_CH2;
    if (voltage_scale == 0.0f) voltage_scale = 1.0f;

    for (int j = 1; j <= OSC_GRID_Y_STEPS - 1; j++) {
        int y = j * y_step;
        float voltage = (float)(height_half - y) / height_float * 10.0f * voltage_scale -
                        voltage_offset;
        char text[24];
        snprintf(text, sizeof(text), "%.1fV", voltage);
        lv_label_set_text(osc_grid_v_labels[j - 1], text);
        lv_obj_set_style_text_color(osc_grid_v_labels[j - 1], lv_color_hex(channel_color), 0);
    }
}

void presenter_osc_wave_redraw(void)
{
    if (!osc_wave_area) return;
    perf_note_wave_redraw();

    osc_state_t st;
    osc_data_snapshot(&st);

    int width  = OSC_WAVE_AREA_W;
    int height = view_osc_wave_display_get_plot_height();
    float time_scale = st.time_scale;

    for (int ch = 0; ch < UI_CH_COUNT; ch++) {
        if (!st.waveform_enabled[ch]) {
            lv_obj_add_flag(osc_wave_line[ch], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(osc_wave_line[ch], LV_OBJ_FLAG_HIDDEN);

        const uint8_t *data; uint32_t len;
        osc_data_waveform_acquire(ch, &data, &len);

        compute_osc_wave_points(s_wave_pts[ch], data, len,
                                OSC_WAVE_RENDER_POINTS,
                                width, height, time_scale,
                                st.voltage_scale[ch], st.voltage_offset[ch]);

        lv_line_set_points(osc_wave_line[ch], s_wave_pts[ch], OSC_WAVE_RENDER_POINTS);
    }
}

/* Shared cursor geometry used by direct line dragging and toolbar trim sliders. */
int presenter_osc_cursor_get_pixel(osc_cursor_t cursor, osc_axis_t axis)
{
    if (cursor >= OSC_CURSOR_COUNT || axis >= OSC_AXIS_COUNT) return 0;
    cursor_pixel_init_once();

    int limit = axis == OSC_AXIS_X ? OSC_WAVE_AREA_W : view_osc_wave_display_get_plot_height();
    return LV_CLAMP(0, s_cursor_pixel[cursor][axis], limit);
}

void presenter_osc_cursor_move_to_pixel(osc_cursor_t cursor, osc_axis_t axis, int pixel)
{
    if (!osc_wave_area || cursor >= OSC_CURSOR_COUNT || axis >= OSC_AXIS_COUNT) return;

    int plot_height = view_osc_wave_display_get_plot_height();
    int limit = axis == OSC_AXIS_X ? OSC_WAVE_AREA_W : plot_height;
    pixel = LV_CLAMP(0, pixel, limit);
    cursor_pixel_init_once();
    s_cursor_pixel[cursor][axis] = pixel;

    lv_obj_t *line = osc_cursor_line[cursor][axis];
    lv_obj_t *label = osc_cursor_label[cursor][axis];
    lv_obj_t *hitbox = osc_cursor_hitbox[cursor][axis];
    if (!line || !label || !hitbox) return;

    lv_obj_invalidate(line);
    lv_obj_invalidate(label);

    int label_w = lv_obj_get_width(label);
    int label_h = lv_obj_get_height(label);
    if (label_w <= 0) label_w = 28;
    if (label_h <= 0) label_h = 18;

    if (axis == OSC_AXIS_X) {
        int line_x = LV_CLAMP(0, pixel - OSC_CURSOR_LINE_THICKNESS / 2,
                              OSC_WAVE_AREA_W - OSC_CURSOR_LINE_THICKNESS);
        int hitbox_x = LV_CLAMP(0, pixel - OSC_CURSOR_HITBOX_THICKNESS / 2,
                                OSC_WAVE_AREA_W - OSC_CURSOR_HITBOX_THICKNESS);
        int label_x = pixel + OSC_CURSOR_LABEL_GAP;
        if (label_x + label_w > OSC_WAVE_AREA_W) {
            label_x = pixel - label_w - OSC_CURSOR_LABEL_GAP;
        }
        label_x = LV_CLAMP(0, label_x, OSC_WAVE_AREA_W - label_w);

        lv_obj_set_pos(line, line_x, 0);
        lv_obj_set_size(line, OSC_CURSOR_LINE_THICKNESS, plot_height);
        lv_obj_set_pos(label, label_x, LV_CLAMP(0, plot_height / 2 - label_h / 2,
                                                plot_height - label_h));
        lv_obj_set_pos(hitbox, hitbox_x, 0);
        lv_obj_set_size(hitbox, OSC_CURSOR_HITBOX_THICKNESS, plot_height);
    } else {
        int line_y = plot_height - pixel;
        int line_obj_y = LV_CLAMP(0, line_y - OSC_CURSOR_LINE_THICKNESS / 2,
                                  plot_height - OSC_CURSOR_LINE_THICKNESS);
        int hitbox_y = LV_CLAMP(0, line_y - OSC_CURSOR_HITBOX_THICKNESS / 2,
                                plot_height - OSC_CURSOR_HITBOX_THICKNESS);
        int label_y = LV_CLAMP(0, line_y - label_h - 2, plot_height - label_h);

        lv_obj_set_pos(line, 0, line_obj_y);
        lv_obj_set_size(line, OSC_WAVE_AREA_W, OSC_CURSOR_LINE_THICKNESS);
        lv_obj_set_pos(label, OSC_WAVE_AREA_W - label_w - OSC_CURSOR_LABEL_GAP, label_y);
        lv_obj_set_pos(hitbox, 0, hitbox_y);
        lv_obj_set_size(hitbox, OSC_WAVE_AREA_W, OSC_CURSOR_HITBOX_THICKNESS);
    }

    lv_obj_move_foreground(line);
    lv_obj_move_foreground(label);
    lv_obj_move_foreground(hitbox);
    lv_obj_invalidate(line);
    lv_obj_invalidate(label);

    ui_channel_t ch = osc_data_get_selected_channel();
    if (ch >= UI_CH_COUNT) return;
    if (axis == OSC_AXIS_X) {
        float time = ui_geom_px_to_time(pixel, osc_data_get_time_scale(), osc_data_get_time_offset());
        osc_data_set_cursor_value(ch,
                                  cursor == OSC_CURSOR_A ? OSC_CURSOR_DATA_AX : OSC_CURSOR_DATA_BX,
                                  time);
    } else {
        float v_scale = osc_data_get_voltage_scale(ch);
        if (v_scale == 0.0f) v_scale = 1.0f;
        float voltage = (pixel * 10.0f / (float)plot_height - 5.0f) * v_scale -
                        osc_data_get_voltage_offset(ch);
        osc_data_set_cursor_value(ch,
                                  cursor == OSC_CURSOR_A ? OSC_CURSOR_DATA_AY : OSC_CURSOR_DATA_BY,
                                  voltage);
    }
}

static bool cursor_obj_is_visible(lv_obj_t *obj)
{
    return obj && !lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

static bool cursor_pick_nearest(const lv_point_t *point, osc_cursor_t *out_cursor, osc_axis_t *out_axis)
{
    if (!point || !out_cursor || !out_axis || !osc_wave_area) return false;

    lv_area_t wave_area;
    lv_obj_get_coords(osc_wave_area, &wave_area);
    int local_x = (int)point->x - wave_area.x1;
    int local_y = (int)point->y - wave_area.y1;
    int plot_height = view_osc_wave_display_get_plot_height();

    if (local_x < 0 || local_x > OSC_WAVE_AREA_W ||
        local_y < 0 || local_y > plot_height) {
        return false;
    }

    int best_dist = OSC_CURSOR_TOUCH_CAPTURE_PX + 1;
    bool found = false;
    for (int ci = 0; ci < OSC_CURSOR_COUNT; ci++) {
        for (int ax = 0; ax < OSC_AXIS_COUNT; ax++) {
            if (!cursor_obj_is_visible(osc_cursor_line[ci][ax])) continue;
            int pixel = presenter_osc_cursor_get_pixel((osc_cursor_t)ci, (osc_axis_t)ax);
            int dist = ax == OSC_AXIS_X ? abs(local_x - pixel)
                                        : abs((plot_height - local_y) - pixel);
            if (dist < best_dist) {
                best_dist = dist;
                *out_cursor = (osc_cursor_t)ci;
                *out_axis = (osc_axis_t)ax;
                found = true;
            }
        }
    }

    return found;
}

static void cursor_drag_to_point(osc_cursor_t cursor, osc_axis_t axis, const lv_point_t *point)
{
    if (!point || !osc_wave_area) return;
    lv_area_t wave_area;
    lv_obj_get_coords(osc_wave_area, &wave_area);

    int pixel = axis == OSC_AXIS_X
                    ? (int)point->x - wave_area.x1
                    : view_osc_wave_display_get_plot_height() - ((int)point->y - wave_area.y1);
    g_osc_cursor_drag_last_cursor = (uint32_t)cursor;
    g_osc_cursor_drag_last_axis = (uint32_t)axis;
    g_osc_cursor_drag_last_x = point->x;
    g_osc_cursor_drag_last_y = point->y;
    g_osc_cursor_drag_last_pixel = pixel;
    presenter_osc_cursor_move_to_pixel(cursor, axis, pixel);
}

static void osc_cursor_drag_cb(lv_event_t *e)
{
    int encoded = (int)(intptr_t)lv_event_get_user_data(e);
    osc_cursor_t cursor = encoded % OSC_CURSOR_COUNT;
    osc_axis_t axis = encoded / OSC_CURSOR_COUNT;

    g_osc_cursor_drag_event_count++;

    lv_indev_t *indev = lv_event_get_indev(e);
    if (!indev) indev = lv_indev_active();
    if (!indev || !osc_wave_area) {
        g_osc_cursor_drag_no_indev_count++;
        return;
    }

    lv_point_t point;
    lv_indev_get_point(indev, &point);
    cursor_drag_to_point(cursor, axis, &point);
}

static void osc_wave_area_cursor_drag_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_event_get_indev(e);
    if (!indev) indev = lv_indev_active();
    if (!indev || !osc_wave_area) return;

    lv_point_t point;
    lv_indev_get_point(indev, &point);

    if (code == LV_EVENT_PRESSED) {
        g_osc_cursor_wave_area_press_count++;
        s_cursor_drag_active = cursor_pick_nearest(&point, &s_cursor_drag_cursor, &s_cursor_drag_axis);
        if (!s_cursor_drag_active) {
            g_osc_cursor_wave_area_no_pick_count++;
            return;
        }
    }

    if (code == LV_EVENT_PRESSING && !s_cursor_drag_active) return;
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        s_cursor_drag_active = false;
        return;
    }

    if (s_cursor_drag_active) {
        g_osc_cursor_drag_event_count++;
        cursor_drag_to_point(s_cursor_drag_cursor, s_cursor_drag_axis, &point);
    }
}

void event_init_osc_wave_display(void)
{
    /* draw_cb 已废弃；cursor 改为 line 自己接 PRESSING（修法 B）。
     * 命中区由 view 创建时调 lv_obj_set_ext_click_area(line, 10) 扩展。
     * user_data 编码：ud = cursor_index + 2*axis；解码：cursor_index=ud%2, axis=ud/2 */
    for (int ci = 0; ci < OSC_CURSOR_COUNT; ci++) {
        for (int ax = 0; ax < 2; ax++) {
            void *ud = (void *)(intptr_t)(ci + 2 * ax);
            lv_obj_add_event_cb(osc_cursor_hitbox[ci][ax], osc_cursor_drag_cb, LV_EVENT_PRESSED, ud);
            lv_obj_add_event_cb(osc_cursor_hitbox[ci][ax], osc_cursor_drag_cb, LV_EVENT_PRESSING, ud);
        }
    }
    lv_obj_add_flag(osc_wave_area, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(osc_wave_area, osc_wave_area_cursor_drag_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(osc_wave_area, osc_wave_area_cursor_drag_cb, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(osc_wave_area, osc_wave_area_cursor_drag_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(osc_wave_area, osc_wave_area_cursor_drag_cb, LV_EVENT_PRESS_LOST, NULL);
}
