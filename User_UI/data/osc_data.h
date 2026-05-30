#ifndef OSC_DATA_H
#define OSC_DATA_H

#include <stdint.h>
#include <stdbool.h>
#include "common/ui_conf.h"
#include "common/ui_osc_types.h"

typedef struct {
    float       cursor_value[CHANNEL_COUNT][cursor_data_count];
    axis_t      cursor_axis[CHANNEL_COUNT][cursor_index_count];
    bool        cursor_enabled[CHANNEL_COUNT];
    float       meas_data[CHANNEL_COUNT][OSC_MEAS_IDX_COUNT];
    uint16_t    meas_types[CHANNEL_COUNT];
    bool        meas_bar_enabled[CHANNEL_COUNT];     /* 底部测量条 CH 按钮开关 */
    bool        meas_modal_enabled[CHANNEL_COUNT];
    bool        waveform_enabled[CHANNEL_COUNT];     /* 波形是否参与绘制 */
    float       time_scale;
    float       time_offset;
    float       voltage_scale[CHANNEL_COUNT];
    float       voltage_offset[CHANNEL_COUNT];
    channel_index_t selected_channel;
    bool        is_acquiring;                        /* 采集 RUN/STOP */
    uint32_t    version;
} osc_state_t;

void     osc_data_init_once(void);
void     osc_data_snapshot(osc_state_t *out);
uint32_t osc_data_get_version(void);

void osc_data_set_cursor_value(channel_index_t ch, cursor_data_index_t idx, float v);
void osc_data_set_cursor_axis(channel_index_t ch, cursor_index_t cursor_idx, axis_t axis);
void osc_data_set_cursor_enabled(channel_index_t ch, bool enabled);

void osc_data_set_meas_value(channel_index_t ch, int meas_idx, float v);
void osc_data_set_meas_types(channel_index_t ch, uint16_t meas_types);
void osc_data_set_meas_bar_enabled(channel_index_t ch, bool enabled);
void osc_data_set_meas_modal_enabled(channel_index_t ch, bool enabled);

void osc_data_set_time_scale(float scale);
void osc_data_set_time_offset(float offset);
void osc_data_set_voltage_scale(channel_index_t ch, float scale);
void osc_data_set_voltage_offset(channel_index_t ch, float offset);

void osc_data_set_selected_channel(channel_index_t ch);
void osc_data_set_acquiring(bool is_acquiring);
void osc_data_set_waveform_enabled(channel_index_t ch, bool enabled);

/* 通道高亮/暗色 —— 纯查表，不依赖 snapshot */
uint32_t osc_data_channel_color(channel_index_t ch);
uint32_t osc_data_channel_color_dim(channel_index_t ch);

/* ---------- 波形：SPSC 双缓冲 ----------
 * 生产者（ADC/示波器线程）：
 *   uint8_t *back = osc_data_waveform_back_buffer(ch);
 *   写入 back[0..len-1]；
 *   osc_data_waveform_commit(ch, len);
 *
 * 消费者（UI 线程）：
 *   const uint8_t *p; uint32_t n;
 *   osc_data_waveform_acquire(ch, &p, &n);
 *   遍历 p[0..n-1]（lock-free）
 */
uint8_t* osc_data_waveform_back_buffer(channel_index_t ch);
void     osc_data_waveform_commit(channel_index_t ch, uint32_t len);
void     osc_data_waveform_acquire(channel_index_t ch, const uint8_t **out, uint32_t *out_len);
uint32_t osc_data_waveform_version(void);

#endif /* OSC_DATA_H */
