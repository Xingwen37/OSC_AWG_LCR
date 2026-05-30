#include "presenter_osc_main_area.h"
#include "../models/model_osc_waveform_producer.h"
#include "../views/view_osc_main_area.h"
#include "data/osc_data.h"
#include "common/ui_geometry.h"

#include <stdio.h>

static void draw_waveform_channel(lv_layer_t *layer, uint32_t color, const uint8_t *data, uint32_t len,
                                  int width, int height, float time_scale,
                                  float voltage_scale, float voltage_offset)
{
    lv_draw_line_dsc_t wave_dsc;
    lv_draw_line_dsc_init(&wave_dsc);
    wave_dsc.color = lv_color_hex(color);
    wave_dsc.width = 2;

    if (data && len > 1) {
        float display_len = DISPLAY_DATA_LENGTH;
        uint32_t data_center = TEST_DATA_LENGTH / 2;
        float height_half = height / 2.0f;
        float height_div_10 = height / 10.0f;
        float width_float = (float)width;
        int width_minus_1 = width - 1;
        float scale_factor = display_len * time_scale;

        for (int i = 0; i < width_minus_1; i++) {
            float center_offset1 = (float)(i - width / 2) / width_float;
            float center_offset2 = (float)((i + 1) - width / 2) / width_float;
            uint32_t idx1 = (uint32_t)((center_offset1 * scale_factor) + data_center);
            uint32_t idx2 = (uint32_t)((center_offset2 * scale_factor) + data_center);
            idx1 = idx1 < len ? idx1 : len - 1;
            idx2 = idx2 < len ? idx2 : len - 1;

            float voltage1 = (float)(data[idx1] * 0.039215686f - 5.0f);
            float voltage2 = (float)(data[idx2] * 0.039215686f - 5.0f);
            float y1 = height_half - (voltage1 + voltage_offset) * voltage_scale * height_div_10;
            float y2 = height_half - (voltage2 + voltage_offset) * voltage_scale * height_div_10;

            wave_dsc.p1.x = i;
            wave_dsc.p1.y = (int)y1;
            wave_dsc.p2.x = i + 1;
            wave_dsc.p2.y = (int)y2;
            lv_draw_line(layer, &wave_dsc);
        }
    }
}

static void draw_event_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    lv_coord_t width = lv_obj_get_width(obj);
    lv_coord_t height = lv_obj_get_height(obj);

    lv_layer_t *layer = lv_event_get_layer(e);
    if (!layer) return;

    osc_state_t s;
    osc_data_snapshot(&s);

    lv_area_t area = { .x1 = 0, .y1 = 0, .x2 = width, .y2 = height };

    lv_draw_rect_dsc_t rect_dsc;
    lv_draw_rect_dsc_init(&rect_dsc);
    rect_dsc.bg_color = lv_color_hex(UI_COLOR_BG_MAIN);
    rect_dsc.radius = 0;
    lv_draw_rect(layer, &rect_dsc, &area);

    int x_step = width / GRID_X_STEPS;
    int y_step = height / GRID_Y_STEPS;

    lv_draw_line_dsc_t line_dsc;
    lv_draw_line_dsc_init(&line_dsc);
    line_dsc.color = lv_color_hex(UI_COLOR_BG_PANEL);
    line_dsc.width = 1;
    line_dsc.dash_width = 4;
    line_dsc.dash_gap = 6;

    int width_half = width / 2;
    float width_float = (float)width;
    float time_range = 10.0f / s.time_scale;

    lv_draw_label_dsc_t label_dsc;
    lv_draw_label_dsc_init(&label_dsc);
    label_dsc.color = lv_color_hex(0xFF9900);
    label_dsc.font = lv_font_default();
    label_dsc.text_local = 1;

    lv_area_t label_area;
    label_area.y1 = height - 25;
    label_area.y2 = height - 5;

    for (int x = 0; x <= width; x += x_step) {
        line_dsc.p1.x = x;
        line_dsc.p1.y = 0;
        line_dsc.p2.x = x;
        line_dsc.p2.y = height;
        lv_draw_line(layer, &line_dsc);

        if (x > 0 && x < width) {
            float time = (float)(x - width_half) / width_float * time_range + s.time_offset;
            char time_text[20];
            snprintf(time_text, sizeof(time_text), "%.1fms", time);
            label_dsc.text = time_text;
            label_area.x1 = x - 30;
            label_area.x2 = x + 30;
            lv_draw_label(layer, &label_dsc, &label_area);
        }
    }

    for (int y = 0; y <= height; y += y_step) {
        line_dsc.p1.x = 0;
        line_dsc.p1.y = y;
        line_dsc.p2.x = width;
        line_dsc.p2.y = y;
        lv_draw_line(layer, &line_dsc);
    }

    channel_index_t selected = s.selected_channel;
    if (selected >= CHANNEL_COUNT) selected = CHANNEL_1;
    int height_half = height / 2;
    float height_float = (float)height;
    float voltage_range = 10.0f / s.voltage_scale[selected];
    uint32_t channel_color = osc_data_channel_color(s.selected_channel);

    lv_draw_label_dsc_t volt_label_dsc;
    lv_draw_label_dsc_init(&volt_label_dsc);
    volt_label_dsc.color = lv_color_hex(channel_color);
    volt_label_dsc.font = lv_font_default();
    volt_label_dsc.text_local = 1;
    volt_label_dsc.align = LV_TEXT_ALIGN_RIGHT;

    lv_area_t volt_label_area;
    volt_label_area.x1 = width - 80;
    volt_label_area.x2 = width - 5;

    for (int y = 0; y <= height; y += y_step) {
        if (y > 0 && y < height) {
            float voltage = (float)(height_half - y) / height_float * voltage_range + s.voltage_offset[selected];
            char voltage_text[20];
            snprintf(voltage_text, sizeof(voltage_text), "%.1fV", voltage);
            volt_label_dsc.text = voltage_text;
            volt_label_area.y1 = y - 10;
            volt_label_area.y2 = y + 10;
            lv_draw_label(layer, &volt_label_dsc, &volt_label_area);
        }
    }

    /* 波形数据：消费者侧 lock-free acquire */
    for (int ch = 0; ch < CHANNEL_COUNT; ch++) {
        if (!s.waveform_enabled[ch]) continue;
        const uint8_t *data; uint32_t len;
        osc_data_waveform_acquire(ch, &data, &len);
        uint32_t color = (ch == CHANNEL_1) ? UI_OSC_COLOR_CH1 : UI_OSC_COLOR_CH2;
        draw_waveform_channel(layer, color, data, len, width, height,
                              s.time_scale, s.voltage_scale[ch], s.voltage_offset[ch]);
    }
}

/* Cursor slider 拖动：像素 → 物理量（spec §6.3 ②） */
static void cursor_slider_value_changed_cb(lv_event_t *e)
{
    int packed = (int)(intptr_t)lv_event_get_user_data(e);
    cursor_index_t cursor_idx = packed % 2;
    axis_t axis = packed / 2;

    /* 视觉对齐保持原行为 */
    if (axis == Y) {
        lv_obj_align(cursor_label[cursor_idx][Y], LV_ALIGN_OUT_TOP_MID,
                     WAVEFORM_WIDTH - 20,
                     WAVEFORM_HEIGHT - lv_slider_get_value(cursor_slider[cursor_idx][Y]) - 20);
        lv_obj_align(cursor_line[cursor_idx][Y], LV_ALIGN_OUT_TOP_MID,
                     0, WAVEFORM_HEIGHT - lv_slider_get_value(cursor_slider[cursor_idx][Y]));
    } else {
        lv_obj_align(cursor_label[cursor_idx][X], LV_ALIGN_OUT_LEFT_MID,
                     lv_slider_get_value(cursor_slider[cursor_idx][X]) - 20, 0);
        lv_obj_align(cursor_line[cursor_idx][X], LV_ALIGN_OUT_LEFT_MID,
                     lv_slider_get_value(cursor_slider[cursor_idx][X]), 0);
    }

    /* 写入物理量到 osc_data */
    osc_state_t s; osc_data_snapshot(&s);
    channel_index_t ch = s.selected_channel;
    if (ch >= CHANNEL_COUNT) return;

    int px = lv_slider_get_value(cursor_slider[cursor_idx][axis]);
    if (axis == X) {
        cursor_data_index_t idx = (cursor_idx == CursorA) ? cursor_AX : cursor_BX;
        osc_data_set_cursor_value(ch, idx, ui_geom_px_to_time(px, s.time_scale, s.time_offset));
    } else {
        cursor_data_index_t idx = (cursor_idx == CursorA) ? cursor_AY : cursor_BY;
        osc_data_set_cursor_value(ch, idx, ui_geom_px_to_voltage(px, s.voltage_scale[ch], s.voltage_offset[ch]));
    }
}

void event_init_osc_main_area(void)
{
    lv_obj_add_event_cb(osc_main_area, draw_event_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(cursor_slider[CursorA][X], cursor_slider_value_changed_cb, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)(CursorA + 2 * X));
    lv_obj_add_event_cb(cursor_slider[CursorA][Y], cursor_slider_value_changed_cb, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)(CursorA + 2 * Y));
    lv_obj_add_event_cb(cursor_slider[CursorB][X], cursor_slider_value_changed_cb, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)(CursorB + 2 * X));
    lv_obj_add_event_cb(cursor_slider[CursorB][Y], cursor_slider_value_changed_cb, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)(CursorB + 2 * Y));
}
