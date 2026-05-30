#include "presenter_oscilloscope_waveform.h"
#include "../models/model_oscilloscope_waveform.h"
#include "../views/view_oscilloscope_waveform.h"

#include <stdio.h>

// 绘制波形的辅助函数
static void draw_waveform_channel(lv_layer_t *layer, uint32_t color, uint8_t *data, uint32_t len,
                                 int width, int height, float time_scale,
                                 float voltage_scale, float voltage_offset) {
    // 初始化绘制参数
    lv_draw_line_dsc_t wave_dsc;
    lv_draw_line_dsc_init(&wave_dsc);
    wave_dsc.color = lv_color_hex(color);
    wave_dsc.width = 2;

    if (data && len > 1) {
        // 计算循环中不变的值
        float display_len = DISPLAY_DATA_LENGTH;
        uint32_t data_center = TEST_DATA_LENGTH / 2;
        float height_half = height / 2.0f;
        float height_div_10 = height / 10.0f;
        float width_float = (float)width;
        int width_minus_1 = width - 1;

        // 预计算缩放因子
        float scale_factor = display_len * time_scale;

        for (int i = 0; i < width_minus_1; i++) {
            // 计算数据索引（考虑时间缩放，从中心开始缩放，使用最中间的1024个数据点）
            float center_offset1 = (float)(i - width / 2) / width_float;
            float center_offset2 = (float)((i + 1) - width / 2) / width_float;
            uint32_t idx1 = (uint32_t)((center_offset1 * scale_factor) + data_center);
            uint32_t idx2 = (uint32_t)((center_offset2 * scale_factor) + data_center);

            // 确保索引在有效范围内
            idx1 = idx1 < len ? idx1 : len - 1;
            idx2 = idx2 < len ? idx2 : len - 1;

            // 将uint8_t数据转换为电压值（0-255对应-5V到5V）
            float voltage1 = (float)(data[idx1] * 0.039215686f - 5.0f); // 10.0f / 255.0f 预计算
            float voltage2 = (float)(data[idx2] * 0.039215686f - 5.0f);

            // 计算Y坐标（考虑电压缩放和偏移）
            float y1 = height_half - (voltage1 + voltage_offset) * voltage_scale * height_div_10;
            float y2 = height_half - (voltage2 + voltage_offset) * voltage_scale * height_div_10;

            // 设置线段坐标并绘制
            wave_dsc.p1.x = i;
            wave_dsc.p1.y = (int)y1;
            wave_dsc.p2.x = i + 1;
            wave_dsc.p2.y = (int)y2;
            lv_draw_line(layer, &wave_dsc);
        }
    }
}

// 绘制回调函数
static void draw_event_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);

    // 获取对象的大小
    lv_coord_t width = lv_obj_get_width(obj);
    lv_coord_t height = lv_obj_get_height(obj);

    // 获取绘制图层
    lv_layer_t *layer = lv_event_get_layer(e);
    if(!layer) return;

    // 定义绘制区域
    lv_area_t area;
    area.x1 = 0;
    area.y1 = 0;
    area.x2 = width;
    area.y2 = height;

    // 绘制背景
    lv_draw_rect_dsc_t rect_dsc;
    lv_draw_rect_dsc_init(&rect_dsc);
    rect_dsc.bg_color = lv_color_hex(UI_COLOR_BG_MAIN);
    rect_dsc.radius = 0;
    lv_draw_rect(layer, &rect_dsc, &area);

    // 获取缩放因子和偏移量
    float time_scale = osc_get_time_scale();
    float time_offset = osc_get_time_offset();

    // 计算网格步长
    int x_step = width / GRID_X_STEPS;
    int y_step = height / GRID_Y_STEPS;

    // 绘制网格
    lv_draw_line_dsc_t line_dsc;
    lv_draw_line_dsc_init(&line_dsc);
    line_dsc.color = lv_color_hex(UI_COLOR_BG_PANEL);
    line_dsc.width = 1;
    line_dsc.dash_width = 4;
    line_dsc.dash_gap = 6;

    // 绘制垂直线
    // 预计算循环外不变的值
    int width_half = width / 2;
    float width_float = (float)width;
    float base_time_range = 10.0f;  // 基础时间范围10ms  ?
    float time_range = base_time_range / time_scale;  // 根据time_scale调整

    // 预初始化标签描述符
    lv_draw_label_dsc_t label_dsc;
    lv_draw_label_dsc_init(&label_dsc);
    label_dsc.color = lv_color_hex(0xFF9900);  // 时间刻度颜色
    label_dsc.font = lv_font_default();
    label_dsc.text_local = 1; // 表示text是本地变量，需要复制

    // 预计算标签区域的固定坐标
    lv_area_t label_area;
    label_area.y1 = height - 25;
    label_area.y2 = height - 5;

    for (int x = 0; x <= width; x += x_step) {
        line_dsc.p1.x = x;
        line_dsc.p1.y = 0;
        line_dsc.p2.x = x;
        line_dsc.p2.y = height;
        lv_draw_line(layer, &line_dsc);

        // 排除最左侧和最右侧的垂直线，添加时间示数
        if (x > 0 && x < width) {
            // 计算时间值（中心为0ms，考虑time_offset）
            float time = (float)(x - width_half) / width_float * time_range + time_offset;

            // 格式化时间文本
            char time_text[20];
            snprintf(time_text, sizeof(time_text), "%.1fms", time);

            // 设置文本内容和动态坐标
            label_dsc.text = time_text;
            label_area.x1 = x - 30;
            label_area.x2 = x + 30;

            // 绘制时间标签
            lv_draw_label(layer, &label_dsc, &label_area);
        }
    }

    // 绘制水平线
    for (int y = 0; y <= height; y += y_step) {
        line_dsc.p1.x = 0;
        line_dsc.p1.y = y;
        line_dsc.p2.x = width;
        line_dsc.p2.y = y;
        lv_draw_line(layer, &line_dsc);
    }

// 获取当前选中的通道
    channel_index_t selected_channel = osc_get_selected_channel();
    float voltage_scale = osc_get_voltage_scale(selected_channel);
    float voltage_offset = osc_get_voltage_offset(selected_channel);

    // 绘制电压示数（仿照时间示数逻辑修改）
    // 预计算循环外不变的值
    int height_half = height / 2;
    float height_float = (float)height;
    float base_voltage_range = 10.0f; // 基础电压范围-5V到5V
    // 注意：这里假设 total_voltage_range 是整个屏幕的高度对应的电压
    float voltage_range = base_voltage_range / voltage_scale;
    uint32_t channel_color = osc_get_selected_channel_color();

    // 初始化电压标签描述符 (使用新的变量名以防冲突)
    lv_draw_label_dsc_t volt_label_dsc;
    lv_draw_label_dsc_init(&volt_label_dsc);
    volt_label_dsc.color = lv_color_hex(channel_color);
    volt_label_dsc.font = lv_font_default();
    volt_label_dsc.text_local = 1;
    volt_label_dsc.align = LV_TEXT_ALIGN_RIGHT; // 关键：右对齐，让数字贴着屏幕右边

    // 预计算标签区域的固定X坐标（放在屏幕右侧）
    lv_area_t volt_label_area;
    volt_label_area.x1 = width - 80;  // 给足宽度防止文字截断
    volt_label_area.x2 = width - 5;   // 距离右边距 5px

    // 核心修改：使用与时间轴一致的循环结构 (y += y_step)
    for (int y = 0; y <= height; y += y_step) {

        // 核心修改：使用与时间轴一致的边界判断 (排除第一条和最后一条线)
        if (y > 0 && y < height) {

            // 计算电压值
            // 逻辑：屏幕向下Y增加，但电压向上增加，所以用 (height_half - y)
            float voltage = (float)(height_half - y) / height_float * voltage_range + voltage_offset;

            // 格式化电压文本
            char voltage_text[20];
            snprintf(voltage_text, sizeof(voltage_text), "%.1fV", voltage);

            // 设置文本内容
            volt_label_dsc.text = voltage_text;

            // 动态设置Y轴区域 (以网格线y为中心，上下各扩展10px)
            volt_label_area.y1 = y - 10;
            volt_label_area.y2 = y + 10;

            // 绘制电压标签
            lv_draw_label(layer, &volt_label_dsc, &volt_label_area);
        }
    }

    // 获取通道特定的电压缩放因子和偏移量
    float voltage_scale_ch1 = osc_get_voltage_scale(CHANNEL_1);
    float voltage_offset_ch1 = osc_get_voltage_offset(CHANNEL_1);
    float voltage_scale_ch2 = osc_get_voltage_scale(CHANNEL_2);
    float voltage_offset_ch2 = osc_get_voltage_offset(CHANNEL_2);

    // 绘制波形 - 通道1
    if (osc_get_waveform_enabled(CHANNEL_1)) {
        uint8_t *data_ch1 = osc_get_waveform_data(CHANNEL_1);
        uint32_t len_ch1 = osc_get_waveform_length(CHANNEL_1);
        draw_waveform_channel(layer, UI_OSC_COLOR_CH1, data_ch1, len_ch1,
                             width, height, time_scale,
                             voltage_scale_ch1, voltage_offset_ch1);
    }

    // 绘制波形 - 通道2
    if (osc_get_waveform_enabled(CHANNEL_2)) {
        uint8_t *data_ch2 = osc_get_waveform_data(CHANNEL_2);
        uint32_t len_ch2 = osc_get_waveform_length(CHANNEL_2);
        draw_waveform_channel(layer, UI_OSC_COLOR_CH2, data_ch2, len_ch2,
                             width, height, time_scale,
                             voltage_scale_ch2, voltage_offset_ch2);
    }
}

static void cursor_line_move_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int index = (int)(intptr_t)lv_event_get_user_data(e);
    cursor_index_t cursor_index = index % 2;
    axis_t axis = index / 2;
    if( axis == Y){
        lv_obj_align(cursor_label[cursor_index][Y], LV_ALIGN_OUT_TOP_MID, WAVEFORM_WIDTH -20,WAVEFORM_HEIGHT - lv_slider_get_value(cursor_slider[cursor_index][Y]) -20);
        lv_obj_align(cursor_line[cursor_index][Y], LV_ALIGN_OUT_TOP_MID, 0, WAVEFORM_HEIGHT - lv_slider_get_value(cursor_slider[cursor_index][Y]));
    }
    else{
        lv_obj_align(cursor_label[cursor_index][X], LV_ALIGN_OUT_LEFT_MID, lv_slider_get_value(cursor_slider[cursor_index][X]) -20,0);
        lv_obj_align(cursor_line[cursor_index][X], LV_ALIGN_OUT_LEFT_MID, lv_slider_get_value(cursor_slider[cursor_index][X]), 0);
    }
}


void event_init_oscilloscope_waveform(void)
{
    // 添加绘制事件回调
    lv_obj_add_event_cb(oscilloscope_waveform, draw_event_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(cursor_line[CursorA][X], cursor_line_move_event_cb, LV_EVENT_VALUE_CHANGED, (void *)(CursorA + 2* X));
    lv_obj_add_event_cb(cursor_line[CursorA][Y], cursor_line_move_event_cb, LV_EVENT_VALUE_CHANGED, (void *)(CursorA + 2* Y));
    lv_obj_add_event_cb(cursor_line[CursorB][X], cursor_line_move_event_cb, LV_EVENT_VALUE_CHANGED, (void *)(CursorB + 2* X));
    lv_obj_add_event_cb(cursor_line[CursorB][Y], cursor_line_move_event_cb, LV_EVENT_VALUE_CHANGED, (void *)(CursorB + 2* Y));
}
