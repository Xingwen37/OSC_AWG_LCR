#include "presenter_osc_wave_display.h"
#include "../models/model_osc_wave_display.h"
#include "../views/view_osc_wave_display.h"
#include "data/osc_data.h"
#include "common/ui_geom.h"
#include "common/ui_conf.h"

#include <stdint.h>
#include <stdio.h>

/* 每通道一份 line 点表，每帧 set_points 触发 LVGL dirty。
 * 2 × 590 × sizeof(lv_point_precise_t) ≈ 9.2 KB（替代原 ~1.6 MB 的双 canvas）。 */
static lv_point_precise_t s_wave_pts[UI_CH_COUNT][OSC_WAVE_AREA_W];

/* 算单通道波形点：与原 draw_osc_wave_channel 的下标/电压/Y 映射 1:1 一致 */
static void compute_osc_wave_points(lv_point_precise_t *pts, const uint8_t *data, uint32_t len,
                                    int width, int height, float time_scale,
                                    float voltage_scale, float voltage_offset)
{
    if (!data || len < 2) {
        for (int i = 0; i < width; i++) {
            pts[i].x = i;
            pts[i].y = height / 2;
        }
        return;
    }

    float display_len = OSC_DISPLAY_DATA_LEN;
    uint32_t data_center = OSC_TEST_DATA_LEN / 2;
    float height_half = height / 2.0f;
    float height_div_10 = height / 10.0f;
    float width_float = (float)width;
    float scale_factor = display_len * time_scale;

    for (int i = 0; i < width; i++) {
        float center_offset = (float)(i - width / 2) / width_float;
        uint32_t idx = (uint32_t)((center_offset * scale_factor) + data_center);
        if (idx >= len) idx = len - 1;

        /* 0..255 线性映射到 -5V..+5V（10/255 ≈ 0.039215686） */
        float voltage = (float)(data[idx] * 0.039215686f - 5.0f);
        float y = height_half - (voltage + voltage_offset) * voltage_scale * height_div_10;

        pts[i].x = i;
        pts[i].y = (lv_value_precise_t)y;
    }
}

void presenter_osc_grid_redraw(void)
{
    if (!osc_wave_area) return;

    osc_state_t st;
    osc_data_snapshot(&st);

    int width  = OSC_WAVE_AREA_W;
    int height = OSC_WAVE_AREA_H;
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
    float voltage_range = 10.0f / voltage_scale;

    for (int j = 1; j <= OSC_GRID_Y_STEPS - 1; j++) {
        int y = j * y_step;
        float voltage = (float)(height_half - y) / height_float * voltage_range + voltage_offset;
        char text[24];
        snprintf(text, sizeof(text), "%.1fV", voltage);
        lv_label_set_text(osc_grid_v_labels[j - 1], text);
        lv_obj_set_style_text_color(osc_grid_v_labels[j - 1], lv_color_hex(channel_color), 0);
    }
}

void presenter_osc_wave_redraw(void)
{
    if (!osc_wave_area) return;

    osc_state_t st;
    osc_data_snapshot(&st);

    int width  = OSC_WAVE_AREA_W;
    int height = OSC_WAVE_AREA_H;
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
                                width, height, time_scale,
                                st.voltage_scale[ch], st.voltage_offset[ch]);

        lv_line_set_points(osc_wave_line[ch], s_wave_pts[ch], width);
    }
}

/* Shared cursor geometry used by direct line dragging and toolbar trim sliders. */
int presenter_osc_cursor_get_pixel(osc_cursor_t cursor, osc_axis_t axis)
{
    if (cursor >= OSC_CURSOR_COUNT || axis >= OSC_AXIS_COUNT) return 0;
    lv_obj_t *line = osc_cursor_line[cursor][axis];
    if (!line) return 0;

    if (axis == OSC_AXIS_X) {
        return LV_CLAMP(0, lv_obj_get_x(line) + lv_obj_get_width(line), OSC_WAVE_AREA_W);
    }

    int pixel = OSC_WAVE_AREA_H - (lv_obj_get_y(line) + lv_obj_get_height(line));
    return LV_CLAMP(0, pixel, OSC_WAVE_AREA_H);
}

void presenter_osc_cursor_move_to_pixel(osc_cursor_t cursor, osc_axis_t axis, int pixel)
{
    if (!osc_wave_area || cursor >= OSC_CURSOR_COUNT || axis >= OSC_AXIS_COUNT) return;

    int limit = axis == OSC_AXIS_X ? OSC_WAVE_AREA_W : OSC_WAVE_AREA_H;
    pixel = LV_CLAMP(0, pixel, limit);

    lv_obj_t *line = osc_cursor_line[cursor][axis];
    lv_obj_t *label = osc_cursor_label[cursor][axis];
    if (!line || !label) return;

    int line_w = lv_obj_get_width(line);
    int line_h = lv_obj_get_height(line);
    int label_w = lv_obj_get_width(label);
    int label_h = lv_obj_get_height(label);
    int line_x_old = lv_obj_get_x(line);
    int line_y_old = lv_obj_get_y(line);
    int label_x_old = lv_obj_get_x(label);
    int label_y_old = lv_obj_get_y(label);

    int line_x_new;
    int line_y_new;
    int label_x_new;
    int label_y_new;
    if (axis == OSC_AXIS_X) {
        line_x_new = LV_CLAMP(0, pixel - line_w, OSC_WAVE_AREA_W - line_w);
        line_y_new = (OSC_WAVE_AREA_H - line_h) / 2;
        label_x_new = LV_CLAMP(0, pixel - label_w - 4, OSC_WAVE_AREA_W - label_w);
        label_y_new = (OSC_WAVE_AREA_H - label_h) / 2;
    } else {
        line_x_new = (OSC_WAVE_AREA_W - line_w) / 2;
        line_y_new = LV_CLAMP(0, OSC_WAVE_AREA_H - pixel - line_h,
                              OSC_WAVE_AREA_H - line_h);
        label_x_new = OSC_WAVE_AREA_W - label_w - 4;
        label_y_new = LV_CLAMP(0, line_y_new - label_h - 2,
                               OSC_WAVE_AREA_H - label_h);
    }

    int x1 = LV_MIN(LV_MIN(line_x_old, line_x_new), LV_MIN(label_x_old, label_x_new));
    int y1 = LV_MIN(LV_MIN(line_y_old, line_y_new), LV_MIN(label_y_old, label_y_new));
    int x2 = LV_MAX(LV_MAX(line_x_old + line_w, line_x_new + line_w),
                    LV_MAX(label_x_old + label_w, label_x_new + label_w));
    int y2 = LV_MAX(LV_MAX(line_y_old + line_h, line_y_new + line_h),
                    LV_MAX(label_y_old + label_h, label_y_new + label_h));

    lv_area_t wave_area;
    lv_obj_get_coords(osc_wave_area, &wave_area);
    const int bbox_pad = 8;
    lv_area_t inv_area = {
        .x1 = wave_area.x1 + x1 - bbox_pad,
        .y1 = wave_area.y1 + y1 - bbox_pad,
        .x2 = wave_area.x1 + x2 + bbox_pad,
        .y2 = wave_area.y1 + y2 + bbox_pad,
    };
    lv_obj_invalidate_area(osc_wave_area, &inv_area);

    lv_obj_set_pos(line, line_x_new, line_y_new);
    lv_obj_set_pos(label, label_x_new, label_y_new);

    ui_channel_t ch = osc_data_get_selected_channel();
    if (ch >= UI_CH_COUNT) return;
    if (axis == OSC_AXIS_X) {
        float time = ui_geom_px_to_time(pixel, osc_data_get_time_scale(), osc_data_get_time_offset());
        osc_data_set_cursor_value(ch,
                                  cursor == OSC_CURSOR_A ? OSC_CURSOR_DATA_AX : OSC_CURSOR_DATA_BX,
                                  time);
    } else {
        float voltage = ui_geom_px_to_voltage(pixel,
                                              osc_data_get_voltage_scale(ch),
                                              osc_data_get_voltage_offset(ch));
        osc_data_set_cursor_value(ch,
                                  cursor == OSC_CURSOR_A ? OSC_CURSOR_DATA_AY : OSC_CURSOR_DATA_BY,
                                  voltage);
    }
}

static void osc_cursor_line_pressing_shared_cb(lv_event_t *e)
{
    int encoded = (int)(intptr_t)lv_event_get_user_data(e);
    osc_cursor_t cursor = encoded % OSC_CURSOR_COUNT;
    osc_axis_t axis = encoded / OSC_CURSOR_COUNT;

    lv_indev_t *indev = lv_indev_active();
    if (!indev || !osc_wave_area) return;

    lv_point_t point;
    lv_indev_get_point(indev, &point);
    lv_area_t wave_area;
    lv_obj_get_coords(osc_wave_area, &wave_area);

    int pixel = axis == OSC_AXIS_X
                    ? (int)point.x - wave_area.x1
                    : OSC_WAVE_AREA_H - ((int)point.y - wave_area.y1);
    presenter_osc_cursor_move_to_pixel(cursor, axis, pixel);
}

void event_init_osc_wave_display(void)
{
    /* draw_cb 已废弃；cursor 改为 line 自己接 PRESSING（修法 B）。
     * 命中区由 view 创建时调 lv_obj_set_ext_click_area(line, 10) 扩展。
     * user_data 编码：ud = cursor_index + 2*axis；解码：cursor_index=ud%2, axis=ud/2 */
    for (int ci = 0; ci < OSC_CURSOR_COUNT; ci++) {
        for (int ax = 0; ax < 2; ax++) {
            void *ud = (void *)(intptr_t)(ci + 2 * ax);
            lv_obj_add_event_cb(osc_cursor_line[ci][ax], osc_cursor_line_pressing_shared_cb, LV_EVENT_PRESSING, ud);
        }
    }
}
