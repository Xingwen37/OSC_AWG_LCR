#include "presenter_osc_wave_display.h"
#include "../models/model_osc_wave_display.h"
#include "../views/view_osc_wave_display.h"
#include "common/osc_format.h"
#include "common/osc_voltage_map.h"
#include "data/osc_data.h"
#include "common/ui_geom.h"
#include "common/ui_conf.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* 每通道一份 line 点表，每帧 set_points 触发 LVGL dirty。
 * 2 × 590 × sizeof(lv_point_precise_t) ≈ 9.2 KB（替代原 ~1.6 MB 的双 canvas）。 */
#define OSC_WAVE_EDGE_SAMPLE_THRESHOLD 42.0f
#define OSC_WAVE_STEP_SAMPLE_THRESHOLD 24.0f
#define OSC_WAVE_STEP_FLAT_THRESHOLD 4.0f
#define OSC_WAVE_MAIN_ALPHA 255U
#define OSC_WAVE_AA_ALPHA 170U
#define OSC_WAVE_GLOW_ALPHA 64U
#define OSC_WAVE_GLOW_FAINT_ALPHA 26U

/* LVGL v9 splits long lv_line objects into many draw tasks. Keep the wave
 * stretched over the full plot width, but cap point count to keep draw task
 * dependency checks from dominating the GUI thread. */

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
static float clamp_float(float value, float min_value, float max_value)
{
    if (value < min_value) return min_value;
    if (value > max_value) return max_value;
    return value;
}

static float sample_wave_catmull(const uint8_t *data, uint32_t len, float pos)
{
    int i1 = (int)pos;
    float t = pos - (float)i1;
    int i0 = i1 - 1;
    int i2 = i1 + 1;
    int i3 = i1 + 2;

    if (i0 < 0) i0 = 0;
    if (i1 < 0) i1 = 0;
    if (i2 >= (int)len) i2 = (int)len - 1;
    if (i3 >= (int)len) i3 = (int)len - 1;

    float p0 = (float)data[i0];
    float p1 = (float)data[i1];
    float p2 = (float)data[i2];
    float p3 = (float)data[i3];
    float t2 = t * t;
    float t3 = t2 * t;
    float value = 0.5f * ((2.0f * p1) +
                          (-p0 + p2) * t +
                          (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                          (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
    return clamp_float(value, 0.0f, 255.0f);
}

__attribute__((unused)) static void compute_osc_wave_points(lv_point_precise_t *pts, const uint8_t *data, uint32_t len,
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

    float height_half = height / 2.0f;
    float height_div_10 = height / 10.0f;
    (void)time_scale;

    for (int i = 0; i < point_count; i++) {
        int x = (i * (width - 1)) / (point_count - 1);
        float pos = ((float)i * (float)(len - 1U)) / (float)(point_count - 1);
        float sample = sample_wave_catmull(data, len, pos);

        /* 0..255 线性映射到 -5V..+5V（10/255 ≈ 0.039215686） */
        float voltage = sample * 0.039215686f - 5.0f;
        float v_per_div = voltage_scale == 0.0f ? 1.0f : voltage_scale;
        float y = height_half - ((voltage + voltage_offset) / v_per_div) * height_div_10;

        pts[i].x = (lv_value_precise_t)x;
        pts[i].y = (lv_value_precise_t)y;
    }
}

static uint16_t rgb565_from_hex(uint32_t hex)
{
    uint32_t r = (hex >> 16) & 0xFFU;
    uint32_t g = (hex >> 8) & 0xFFU;
    uint32_t b = hex & 0xFFU;
    return (uint16_t)(((r & 0xF8U) << 8) | ((g & 0xFCU) << 3) | (b >> 3));
}

static uint16_t blend_rgb565(uint16_t dst, uint16_t src, uint8_t alpha)
{
    if (alpha == 0U) return dst;
    if (alpha >= 255U) return src;

    uint32_t sr = (uint32_t)((src >> 11) & 0x1FU) * 255U / 31U;
    uint32_t sg = (uint32_t)((src >> 5) & 0x3FU) * 255U / 63U;
    uint32_t sb = (uint32_t)(src & 0x1FU) * 255U / 31U;
    uint32_t dr = (uint32_t)((dst >> 11) & 0x1FU) * 255U / 31U;
    uint32_t dg = (uint32_t)((dst >> 5) & 0x3FU) * 255U / 63U;
    uint32_t db = (uint32_t)(dst & 0x1FU) * 255U / 31U;
    uint32_t inv = 255U - alpha;
    uint32_t r = (sr * alpha + dr * inv + 127U) / 255U;
    uint32_t g = (sg * alpha + dg * inv + 127U) / 255U;
    uint32_t b = (sb * alpha + db * inv + 127U) / 255U;
    return (uint16_t)(((r & 0xF8U) << 8) | ((g & 0xFCU) << 3) | (b >> 3));
}

static void canvas_clear_rgb565(lv_draw_buf_t *draw_buf)
{
    if (!draw_buf || !draw_buf->data) return;

    const uint16_t bg = rgb565_from_hex(UI_COLOR_BG_MAIN);
    uint32_t stride_px = draw_buf->header.stride / sizeof(uint16_t);
    uint16_t *row = (uint16_t *)draw_buf->data;
    for (int y = 0; y < OSC_WAVE_AREA_H; y++) {
        for (int x = 0; x < OSC_WAVE_AREA_W; x++) {
            row[x] = bg;
        }
        row += stride_px;
    }
}

static void canvas_put_blend(lv_draw_buf_t *draw_buf, int x, int y, int height,
                             uint16_t color, uint8_t alpha)
{
    if (!draw_buf || !draw_buf->data) return;
    if (x < 0 || x >= OSC_WAVE_AREA_W || y < 0 || y >= height || y >= OSC_WAVE_AREA_H) return;

    uint16_t *px = (uint16_t *)lv_draw_buf_goto_xy(draw_buf, (uint32_t)x, (uint32_t)y);
    *px = blend_rgb565(*px, color, alpha);
}

static float sample_to_voltage(ui_channel_t ch, float sample, bool probe_x10)
{
    return osc_voltage_code_to_volts(ch, (int32_t)(sample - 128.0f), probe_x10);
}

static float sample_to_y(ui_channel_t ch, float sample, int height, float voltage_scale,
                         float voltage_offset, bool probe_x10)
{
    float v_per_div = voltage_scale == 0.0f ? 1.0f : voltage_scale;
    float voltage = sample_to_voltage(ch, sample, probe_x10);
    float y = (float)height * 0.5f -
              ((voltage + voltage_offset) / v_per_div) * ((float)height / 10.0f);
    return clamp_float(y, 0.0f, (float)(height - 1));
}

static float sample_wave_edge_aware(const uint8_t *data, uint32_t len, float pos)
{
    if (!data || len == 0U) return 128.0f;
    if (len == 1U) return (float)data[0];

    int i = (int)pos;
    if (i < 0) i = 0;
    if (i >= (int)len - 1) i = (int)len - 2;
    float p1 = (float)data[i];
    float p2 = (float)data[i + 1];
    float delta = p2 > p1 ? p2 - p1 : p1 - p2;
    if (delta >= OSC_WAVE_EDGE_SAMPLE_THRESHOLD) {
        float t = clamp_float(pos - (float)i, 0.0f, 1.0f);
        return p1 + (p2 - p1) * t;
    }
    return sample_wave_catmull(data, len, pos);
}

static float sample_wave_display_smooth(const uint8_t *data, uint32_t len, float pos)
{
    if (!data || len < 3U) return sample_wave_edge_aware(data, len, pos);

    int center = (int)pos;
    if (center < 1) center = 1;
    if (center >= (int)len - 2) center = (int)len - 2;

    float d0 = (float)data[center] - (float)data[center - 1];
    float d1 = (float)data[center + 1] - (float)data[center];
    if (d0 < 0.0f) d0 = -d0;
    if (d1 < 0.0f) d1 = -d1;
    if (d0 >= OSC_WAVE_EDGE_SAMPLE_THRESHOLD || d1 >= OSC_WAVE_EDGE_SAMPLE_THRESHOLD) {
        return sample_wave_edge_aware(data, len, pos);
    }

    float p0 = pos - 0.75f;
    float p1 = pos;
    float p2 = pos + 0.75f;
    if (p0 < 0.0f) p0 = 0.0f;
    if (p2 > (float)(len - 1U)) p2 = (float)(len - 1U);
    float s0 = sample_wave_catmull(data, len, p0);
    float s1 = sample_wave_catmull(data, len, p1);
    float s2 = sample_wave_catmull(data, len, p2);
    return (s0 + 2.0f * s1 + s2) * 0.25f;
}

static bool waveform_is_step_like(const uint8_t *data, uint32_t len)
{
    if (!data || len < 8U) return false;

    uint8_t min_sample = 255U;
    uint8_t max_sample = 0U;
    for (uint32_t i = 0U; i < len; i++) {
        if (data[i] < min_sample) min_sample = data[i];
        if (data[i] > max_sample) max_sample = data[i];
    }

    uint32_t span = (uint32_t)max_sample - (uint32_t)min_sample;
    if (span < 32U) return false;

    uint32_t low_limit = (uint32_t)min_sample + span / 5U;
    uint32_t high_limit = (uint32_t)max_sample - span / 5U;
    uint32_t low_cluster = 0U;
    uint32_t high_cluster = 0U;
    uint32_t middle = 0U;
    uint32_t jumps = 0U;
    uint32_t strong_jumps = 0U;
    for (uint32_t i = 0U; i < len; i++) {
        if ((uint32_t)data[i] <= low_limit) low_cluster++;
        else if ((uint32_t)data[i] >= high_limit) high_cluster++;
        else middle++;
    }

    for (uint32_t i = 1U; i < len; i++) {
        float d = (float)data[i] - (float)data[i - 1U];
        if (d < 0.0f) d = -d;
        if (d >= OSC_WAVE_STEP_SAMPLE_THRESHOLD) jumps++;
        if (d >= (float)span * 0.35f) strong_jumps++;
    }

    uint32_t clustered = low_cluster + high_cluster;
    return strong_jumps >= 1U &&
           jumps >= 2U &&
           jumps <= (len / 8U) &&
           low_cluster >= (len / 5U) &&
           high_cluster >= (len / 5U) &&
           clustered >= ((len * 2U) / 3U) &&
           middle <= (len / 4U);
}

static void draw_soft_point(lv_draw_buf_t *draw_buf, int x, float yf, int height, uint16_t color)
{
    int y = (int)yf;
    float frac = yf - (float)y;
    uint8_t upper = (uint8_t)((1.0f - frac) * (float)OSC_WAVE_AA_ALPHA);
    uint8_t lower = (uint8_t)(frac * (float)OSC_WAVE_AA_ALPHA);

    canvas_put_blend(draw_buf, x, y - 2, height, color, OSC_WAVE_GLOW_FAINT_ALPHA);
    canvas_put_blend(draw_buf, x, y - 1, height, color, OSC_WAVE_GLOW_ALPHA);
    canvas_put_blend(draw_buf, x, y, height, color, OSC_WAVE_MAIN_ALPHA);
    canvas_put_blend(draw_buf, x, y + 1, height, color, OSC_WAVE_GLOW_ALPHA);
    canvas_put_blend(draw_buf, x, y + 2, height, color, OSC_WAVE_GLOW_FAINT_ALPHA);
    canvas_put_blend(draw_buf, x, y, height, color, upper);
    canvas_put_blend(draw_buf, x, y + 1, height, color, lower);
}

static void draw_vertical_span(lv_draw_buf_t *draw_buf, int x, float y0, float y1,
                               int height, uint16_t color, bool edge)
{
    if (y1 < y0) {
        float tmp = y0;
        y0 = y1;
        y1 = tmp;
    }

    int start = (int)y0;
    int end = (int)y1;
    if (start < 0) start = 0;
    if (end >= height) end = height - 1;

    for (int y = start; y <= end; y++) {
        canvas_put_blend(draw_buf, x, y, height, color, OSC_WAVE_MAIN_ALPHA);
        if (!edge) {
            canvas_put_blend(draw_buf, x - 1, y, height, color, OSC_WAVE_GLOW_ALPHA);
            canvas_put_blend(draw_buf, x + 1, y, height, color, OSC_WAVE_GLOW_ALPHA);
        }
    }
    if (!edge) {
        canvas_put_blend(draw_buf, x, start - 1, height, color, OSC_WAVE_GLOW_ALPHA);
        canvas_put_blend(draw_buf, x, end + 1, height, color, OSC_WAVE_GLOW_ALPHA);
    }
}

static void draw_aa_segment(lv_draw_buf_t *draw_buf, float x0, float y0, float x1, float y1,
                            int height, uint16_t color)
{
    float dx = x1 - x0;
    float dy = y1 - y0;
    if (dx < 0.0f) dx = -dx;
    if (dy < 0.0f) dy = -dy;

    int steps = (int)((dx > dy ? dx : dy) * 2.0f) + 1;
    if (steps < 1) steps = 1;

    for (int i = 0; i <= steps; i++) {
        float t = (float)i / (float)steps;
        float xf = x0 + (x1 - x0) * t;
        float yf = y0 + (y1 - y0) * t;
        int x = (int)(xf + 0.5f);
        int y = (int)yf;
        float frac = yf - (float)y;
        uint8_t upper = (uint8_t)((1.0f - frac) * (float)OSC_WAVE_AA_ALPHA);
        uint8_t lower = (uint8_t)(frac * (float)OSC_WAVE_AA_ALPHA);

        canvas_put_blend(draw_buf, x, y, height, color, upper);
        canvas_put_blend(draw_buf, x, y + 1, height, color, lower);
        canvas_put_blend(draw_buf, x, y - 1, height, color, OSC_WAVE_GLOW_FAINT_ALPHA);
        canvas_put_blend(draw_buf, x, y + 2, height, color, OSC_WAVE_GLOW_FAINT_ALPHA);
    }
}

static void draw_wave_channel_interpolated(ui_channel_t ch, lv_draw_buf_t *draw_buf,
                                           const uint8_t *data, uint32_t len,
                                           int width, int height, float voltage_scale,
                                           float voltage_offset, bool probe_x10, uint16_t color)
{
    float prev_y = sample_to_y(ch, sample_wave_display_smooth(data, len, 0.0f),
                               height, voltage_scale, voltage_offset, probe_x10);
    draw_soft_point(draw_buf, 0, prev_y, height, color);

    for (int x = 1; x < width; x++) {
        float pos = ((float)x * (float)(len - 1U)) / (float)(width - 1);
        int idx = (int)pos;
        if (idx >= (int)len - 1) idx = (int)len - 2;
        float sample = sample_wave_display_smooth(data, len, pos);
        float y = sample_to_y(ch, sample, height, voltage_scale, voltage_offset, probe_x10);
        float d_sample = (float)data[idx + 1] - (float)data[idx];
        if (d_sample < 0.0f) d_sample = -d_sample;

        bool edge = d_sample >= OSC_WAVE_EDGE_SAMPLE_THRESHOLD;
        if (edge) {
            draw_vertical_span(draw_buf, x, prev_y, y, height, color, edge);
        } else {
            draw_aa_segment(draw_buf, (float)(x - 1), prev_y, (float)x, y, height, color);
        }
        prev_y = y;
    }
}

static void draw_wave_channel_step(ui_channel_t ch, lv_draw_buf_t *draw_buf,
                                   const uint8_t *data, uint32_t len,
                                   int width, int height, float voltage_scale,
                                   float voltage_offset, bool probe_x10, uint16_t color)
{
    uint8_t min_sample = 255U;
    uint8_t max_sample = 0U;
    for (uint32_t i = 0U; i < len; i++) {
        if (data[i] < min_sample) min_sample = data[i];
        if (data[i] > max_sample) max_sample = data[i];
    }

    float low = (float)min_sample;
    float high = (float)max_sample;
    float mid = (low + high) * 0.5f;
    float low_sum = 0.0f;
    float high_sum = 0.0f;
    uint32_t low_count = 0U;
    uint32_t high_count = 0U;
    for (uint32_t i = 0U; i < len; i++) {
        if ((float)data[i] < mid) {
            low_sum += (float)data[i];
            low_count++;
        } else {
            high_sum += (float)data[i];
            high_count++;
        }
    }
    if (low_count > 0U) low = low_sum / (float)low_count;
    if (high_count > 0U) high = high_sum / (float)high_count;
    if (high < low) {
        float tmp = high;
        high = low;
        low = tmp;
    }

    float span = high - low;
    float low_threshold = low + span * 0.42f;
    float high_threshold = low + span * 0.58f;
    bool state_high = (float)data[0] >= mid;
    float prev_y = sample_to_y(ch, state_high ? high : low, height, voltage_scale,
                               voltage_offset, probe_x10);
    draw_soft_point(draw_buf, 0, prev_y, height, color);

    for (int x = 1; x < width; x++) {
        uint32_t idx = (uint32_t)(((uint64_t)x * (uint64_t)(len - 1U)) /
                                  (uint64_t)(width - 1));
        if (idx >= len) idx = len - 1U;

        float sample = (float)data[idx];
        bool next_high = state_high;
        if (state_high) {
            if (sample <= low_threshold) next_high = false;
        } else {
            if (sample >= high_threshold) next_high = true;
        }

        float y = sample_to_y(ch, next_high ? high : low, height, voltage_scale,
                              voltage_offset, probe_x10);
        if (next_high != state_high) {
            draw_aa_segment(draw_buf, (float)(x - 1), prev_y, (float)x, prev_y, height, color);
            draw_vertical_span(draw_buf, x, prev_y, y, height, color, true);
        } else {
            draw_aa_segment(draw_buf, (float)(x - 1), prev_y, (float)x, prev_y, height, color);
        }

        state_high = next_high;
        prev_y = y;
    }
}

static void draw_wave_channel_envelope(ui_channel_t ch, lv_draw_buf_t *draw_buf,
                                       const uint8_t *data, uint32_t len,
                                       int width, int height, float voltage_scale,
                                       float voltage_offset, bool probe_x10, uint16_t color)
{
    for (int x = 0; x < width; x++) {
        uint32_t start = ((uint32_t)x * len) / (uint32_t)width;
        uint32_t end = ((uint32_t)(x + 1) * len) / (uint32_t)width;
        if (end <= start) end = start + 1U;
        if (end > len) end = len;

        uint8_t min_sample = 255U;
        uint8_t max_sample = 0U;
        for (uint32_t i = start; i < end; i++) {
            if (data[i] < min_sample) min_sample = data[i];
            if (data[i] > max_sample) max_sample = data[i];
        }

        float y_min = sample_to_y(ch, (float)max_sample, height, voltage_scale,
                                  voltage_offset, probe_x10);
        float y_max = sample_to_y(ch, (float)min_sample, height, voltage_scale,
                                  voltage_offset, probe_x10);
        bool edge = (max_sample - min_sample) >= (uint8_t)OSC_WAVE_EDGE_SAMPLE_THRESHOLD;
        if (edge || y_max - y_min > 1.2f) {
            draw_vertical_span(draw_buf, x, y_min, y_max, height, color, edge);
        } else {
            draw_soft_point(draw_buf, x, (y_min + y_max) * 0.5f, height, color);
        }
    }
}

static void draw_wave_channel(ui_channel_t ch, lv_draw_buf_t *draw_buf,
                              const uint8_t *data, uint32_t len,
                              int width, int height, float voltage_scale,
                              float voltage_offset, bool probe_x10, uint16_t color)
{
    if (!data || len < 2U) {
        draw_soft_point(draw_buf, 0, (float)height * 0.5f, height, color);
        return;
    }

    if (waveform_is_step_like(data, len)) {
        draw_wave_channel_step(ch, draw_buf, data, len, width, height,
                               voltage_scale, voltage_offset, probe_x10, color);
    } else if (len <= (uint32_t)width) {
        draw_wave_channel_interpolated(ch, draw_buf, data, len, width, height,
                                       voltage_scale, voltage_offset, probe_x10, color);
    } else {
        draw_wave_channel_envelope(ch, draw_buf, data, len, width, height,
                                   voltage_scale, voltage_offset, probe_x10, color);
    }
}

static void apply_display_window(const osc_state_t *st, const uint8_t **data, uint32_t *len)
{
    uint32_t start;
    uint32_t span;

    if (st == NULL || data == NULL || len == NULL || *data == NULL || *len < 2U)
    {
        return;
    }
    if (!st->display_window_enabled || st->display_window_len < 2U)
    {
        return;
    }

    start = st->display_window_start;
    if (start >= *len)
    {
        return;
    }

    span = st->display_window_len;
    if (span > (*len - start))
    {
        span = *len - start;
    }
    if (span < 2U)
    {
        return;
    }

    *data = &(*data)[start];
    *len = span;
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
    float grid_time_scale = st.display_window_enabled ?
                            st.display_window_time_scale :
                            st.time_scale;

    /* 时间标签：跟原 grid_canvas 上的 snprintf("%.1fms", time) 一致 */
    for (int i = 1; i <= OSC_GRID_X_STEPS - 1; i++) {
        int x = i * x_step;
        float time_s = ((float)(x - width_half) / width_float) * (10.0f * grid_time_scale) +
                       st.time_offset;
        char text[24];
        osc_format_time(text, sizeof(text), time_s);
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
        osc_format_voltage(text, sizeof(text), voltage);
        lv_label_set_text(osc_grid_v_labels[j - 1], text);
        lv_obj_set_style_text_color(osc_grid_v_labels[j - 1], lv_color_hex(channel_color), 0);
    }
}

void presenter_osc_wave_redraw(void)
{
    if (!osc_wave_area || !osc_wave_canvas) return;
    perf_note_wave_redraw();

    osc_state_t st;
    osc_data_snapshot(&st);

    int width  = OSC_WAVE_AREA_W;
    int height = view_osc_wave_display_get_plot_height();
    lv_draw_buf_t *draw_buf = lv_canvas_get_draw_buf(osc_wave_canvas);
    if (!draw_buf || !draw_buf->data) return;

    static const uint32_t ch_hex[UI_CH_COUNT] = {
        UI_OSC_COLOR_CH1, UI_OSC_COLOR_CH2,
    };
    canvas_clear_rgb565(draw_buf);

    for (int ch = 0; ch < UI_CH_COUNT; ch++) {
        if (!st.waveform_enabled[ch]) {
            continue;
        }

        const uint8_t *data; uint32_t len;
        osc_data_waveform_acquire(ch, &data, &len);
        apply_display_window(&st, &data, &len);
        draw_wave_channel((ui_channel_t)ch, draw_buf, data, len, width, height,
                          st.voltage_scale[ch], st.voltage_offset[ch],
                          st.probe_x10[ch], rgb565_from_hex(ch_hex[ch]));
    }

    lv_draw_buf_invalidate_cache(draw_buf->data, draw_buf->header.stride,
                                 LV_COLOR_FORMAT_RGB565, NULL);
    lv_obj_invalidate(osc_wave_canvas);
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
