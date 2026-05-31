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
        lv_label_set_text_fmt(osc_grid_t_labels[i - 1], "%.1fms", t);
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
        lv_label_set_text_fmt(osc_grid_v_labels[j - 1], "%.1fV", voltage);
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

/* PRESSING 回调：用 indev 当前指针位置驱动 cursor 几何 + osc_data setter。
 * 拖动期间持续触发；setter 内部"值未变不递增 version"已短路重复值。
 * 命中区由 lv_obj_set_ext_click_area(line, 10) 扩展，无需 ADV_HITTEST。 */
static void osc_cursor_line_pressing_cb(lv_event_t *e)
{
    int index = (int)(intptr_t)lv_event_get_user_data(e);
    osc_cursor_t cursor_index = index % 2;
    osc_axis_t axis = index / 2;

    lv_indev_t *indev = lv_indev_active();
    if (!indev) return;
    lv_point_t p;
    lv_indev_get_point(indev, &p);

    /* 把指针绝对坐标转成 osc_wave_area（即 waveform_area）相对坐标 */
    lv_area_t wa;
    lv_obj_get_coords(osc_wave_area, &wa);
    int rel_x = (int)p.x - wa.x1;
    int rel_y = (int)p.y - wa.y1;

    /* set_pos 直写坐标,跳过 lv_obj_align 的父容器 layout 重算.
     * 几何换算:
     *   LV_ALIGN_OUT_LEFT_MID(x_ofs, y_ofs)
     *     → obj 右边贴父左边、垂直居中、再加偏移
     *     → set_pos(x_ofs - obj_w, (parent_h - obj_h)/2 + y_ofs)
     *   LV_ALIGN_OUT_TOP_MID(x_ofs, y_ofs)
     *     → obj 下边贴父上边、水平居中、再加偏移
     *     → set_pos((parent_w - obj_w)/2 + x_ofs, y_ofs - obj_h)
     * obj_w/h 在创建期定型(line set_points 已固定,label 受文本/字体)
     * 但每帧 get_width/height 仅读取缓存的 ext_draw_size,不走 layout.
     *
     * 闪烁修复:set_pos 内部会对 line/label 的 旧+新 各 invalidate 一次,
     * 当旧+新位置不交叠时 LVGL 把它们当成两个独立 dirty rect 分别推送 —
     * 先把旧位置 partial-by-partial 全擦完(8 个 chunk × 1 ms),再画新
     * 位置,中间 ~10 ms 屏幕上 cursor 真的不存在,LTDC 扫到这状态 → 拖动
     * 时看到 cursor "消失一下出现一下".
     *
     * 解法:在 set_pos 之前先 lv_obj_invalidate_area 一个覆盖 4 个 bbox
     * (line 旧/新 + label 旧/新)并集的大矩形.LVGL 的 _lv_inv_area 在
     * lv_refr.c:291 检测后续 invalidate 是否完全在已有 area 内部,在内部
     * 就 return 不重复保存 → set_pos 触发的 4 次 invalidate 全被吞进我们
     * 的大区域,最终 disp->inv_areas[] 只有一个大 rect → 一组 partial
     * chunk 推完里就完成"擦旧 + 画新",中间状态消失.
     *
     * BBOX_PAD 加几个像素余量,保护 line widget 的 ext_draw_size:LVGL
     * 内部 invalidate 会按 obj.coords + ext_size 扩展,如果我们的大区域
     * 没盖住 ext 部分,_lv_area_is_in 会返回 false,合并就失败. */
    const int BBOX_PAD = 8;

    if (axis == OSC_AXIS_X) {
        int px = LV_CLAMP(0, rel_x, OSC_WAVE_AREA_W);

        lv_obj_t *line  = osc_cursor_line[cursor_index][OSC_AXIS_X];
        lv_obj_t *label = osc_cursor_label[cursor_index][OSC_AXIS_X];
        int line_w  = lv_obj_get_width(line);
        int line_h  = lv_obj_get_height(line);
        int label_w = lv_obj_get_width(label);
        int label_h = lv_obj_get_height(label);

        /* 旧位置 */
        int line_x_old  = lv_obj_get_x(line);
        int line_y_old  = lv_obj_get_y(line);
        int label_x_old = lv_obj_get_x(label);
        int label_y_old = lv_obj_get_y(label);

        /* 新位置 */
        int line_x_new  = px - line_w;
        int line_y_new  = (OSC_WAVE_AREA_H - line_h) / 2;
        int label_x_new = (px - 20) - label_w;
        int label_y_new = (OSC_WAVE_AREA_H - label_h) / 2;

        /* 4 个 bbox 并集(相对 wave_area) */
        int x1 = LV_MIN(LV_MIN(line_x_old, line_x_new), LV_MIN(label_x_old, label_x_new));
        int y1 = LV_MIN(LV_MIN(line_y_old, line_y_new), LV_MIN(label_y_old, label_y_new));
        int x2 = LV_MAX(LV_MAX(line_x_old + line_w, line_x_new + line_w),
                        LV_MAX(label_x_old + label_w, label_x_new + label_w));
        int y2 = LV_MAX(LV_MAX(line_y_old + line_h, line_y_new + line_h),
                        LV_MAX(label_y_old + label_h, label_y_new + label_h));

        /* 转绝对屏幕坐标 + ext padding */
        lv_area_t inv_area = {
            .x1 = wa.x1 + x1 - BBOX_PAD,
            .y1 = wa.y1 + y1 - BBOX_PAD,
            .x2 = wa.x1 + x2 + BBOX_PAD,
            .y2 = wa.y1 + y2 + BBOX_PAD,
        };
        lv_obj_invalidate_area(osc_wave_area, &inv_area);

        /* line: align(LV_ALIGN_OUT_LEFT_MID, px, 0) */
        lv_obj_set_pos(line,  line_x_new,  line_y_new);
        /* label: align(LV_ALIGN_OUT_LEFT_MID, px - 20, 0) */
        lv_obj_set_pos(label, label_x_new, label_y_new);

        ui_channel_t ch = osc_data_get_selected_channel();
        if (ch >= UI_CH_COUNT) return;
        float t = ui_geom_px_to_time(px, osc_data_get_time_scale(), osc_data_get_time_offset());
        osc_data_set_cursor_value(ch, cursor_index == OSC_CURSOR_A ? OSC_CURSOR_DATA_AX : OSC_CURSOR_DATA_BX, t);
    } else {
        /* Y 轴沿用旧 slider 的 0=底、H=顶坐标系给 ui_geom_px_to_voltage，
         * 与改造前物理量计算 1:1 一致。 */
        int rel_y_clamped = LV_CLAMP(0, rel_y, OSC_WAVE_AREA_H);
        int slider_equivalent = OSC_WAVE_AREA_H - rel_y_clamped;

        lv_obj_t *line  = osc_cursor_line[cursor_index][OSC_AXIS_Y];
        lv_obj_t *label = osc_cursor_label[cursor_index][OSC_AXIS_Y];
        int line_w  = lv_obj_get_width(line);
        int line_h  = lv_obj_get_height(line);
        int label_w = lv_obj_get_width(label);
        int label_h = lv_obj_get_height(label);

        /* 旧位置 */
        int line_x_old  = lv_obj_get_x(line);
        int line_y_old  = lv_obj_get_y(line);
        int label_x_old = lv_obj_get_x(label);
        int label_y_old = lv_obj_get_y(label);

        /* 新位置 */
        int line_x_new  = (OSC_WAVE_AREA_W - line_w) / 2;
        int line_y_new  = (OSC_WAVE_AREA_H - slider_equivalent) - line_h;
        int label_x_new = (OSC_WAVE_AREA_W - label_w) / 2 + (OSC_WAVE_AREA_W - 20);
        int label_y_new = (OSC_WAVE_AREA_H - slider_equivalent - 20) - label_h;

        /* 4 个 bbox 并集(相对 wave_area) */
        int x1 = LV_MIN(LV_MIN(line_x_old, line_x_new), LV_MIN(label_x_old, label_x_new));
        int y1 = LV_MIN(LV_MIN(line_y_old, line_y_new), LV_MIN(label_y_old, label_y_new));
        int x2 = LV_MAX(LV_MAX(line_x_old + line_w, line_x_new + line_w),
                        LV_MAX(label_x_old + label_w, label_x_new + label_w));
        int y2 = LV_MAX(LV_MAX(line_y_old + line_h, line_y_new + line_h),
                        LV_MAX(label_y_old + label_h, label_y_new + label_h));

        /* 转绝对屏幕坐标 + ext padding */
        lv_area_t inv_area = {
            .x1 = wa.x1 + x1 - BBOX_PAD,
            .y1 = wa.y1 + y1 - BBOX_PAD,
            .x2 = wa.x1 + x2 + BBOX_PAD,
            .y2 = wa.y1 + y2 + BBOX_PAD,
        };
        lv_obj_invalidate_area(osc_wave_area, &inv_area);

        /* line: align(LV_ALIGN_OUT_TOP_MID, 0, OSC_WAVE_AREA_H - slider_equivalent) */
        lv_obj_set_pos(line,  line_x_new,  line_y_new);
        /* label: align(LV_ALIGN_OUT_TOP_MID, OSC_WAVE_AREA_W - 20, OSC_WAVE_AREA_H - slider_equivalent - 20) */
        lv_obj_set_pos(label, label_x_new, label_y_new);

        ui_channel_t ch = osc_data_get_selected_channel();
        if (ch >= UI_CH_COUNT) return;
        float v = ui_geom_px_to_voltage(slider_equivalent, osc_data_get_voltage_scale(ch), osc_data_get_voltage_offset(ch));
        osc_data_set_cursor_value(ch, cursor_index == OSC_CURSOR_A ? OSC_CURSOR_DATA_AY : OSC_CURSOR_DATA_BY, v);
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
            lv_obj_add_event_cb(osc_cursor_line[ci][ax], osc_cursor_line_pressing_cb, LV_EVENT_PRESSING, ud);
        }
    }
}
