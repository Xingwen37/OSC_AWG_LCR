#ifndef OSC_DATA_H
#define OSC_DATA_H

/* OSC 标量数据层：snapshot + version + lock。
 * 数据层不依赖 LVGL；枚举/常量沿用 common/ui_osc_helper.h（commit 12 前 helper 仍是定义来源）。 */
#include "common/ui_osc_meta.h"
#include <stdint.h>
#include <stdbool.h>

/* OSC 标量状态快照。波形像素缓冲不在此（见 commit 5 双缓冲 API）。 */
typedef struct {
    /* 底部测量栏（每通道） */
    float    meas_value[UI_CH_COUNT][OSC_MEAS_BTN_COUNT];
    uint16_t meas_types[UI_CH_COUNT];
    bool     ch_enabled[UI_CH_COUNT];
    bool     meas_modal_enabled[UI_CH_COUNT];

    /* 光标（每通道） */
    float  cursor_value[UI_CH_COUNT][OSC_CURSOR_DATA_COUNT];
    osc_axis_t cursor_axis[UI_CH_COUNT][OSC_CURSOR_COUNT];
    bool   cursor_enabled[UI_CH_COUNT];

    /* 波形标量参数 */
    float time_scale;
    float time_offset;
    float voltage_scale[UI_CH_COUNT];
    float voltage_offset[UI_CH_COUNT];
    bool  waveform_enabled[UI_CH_COUNT];
    bool  is_running;

    /* 当前选中通道 */
    ui_channel_t selected_channel;

    /* 数据版本号（每次 setter 自增；view 端脏标志比对用） */
    uint32_t version;
} osc_state_t;

/* ---------- 字段分组（用于细粒度版本订阅） ---------- */
typedef enum {
    OSC_GROUP_MEAS,        /* meas_value/meas_types/ch_enabled/meas_modal_enabled */
    OSC_GROUP_CURSOR,      /* cursor_value/cursor_axis/cursor_enabled */
    OSC_GROUP_WAVE_PARAM,  /* time_scale/time_offset/voltage_scale/voltage_offset/waveform_enabled/is_running */
    OSC_GROUP_SELECTION,   /* selected_channel */
    OSC_GROUP_COUNT
} osc_group_t;

uint32_t osc_data_get_group_version(osc_group_t group);

/* ---------- 生命周期与快照 ---------- */
void     osc_data_init_once(void);
void     osc_data_snapshot(osc_state_t *out);

/* ---------- 标量 getter（单字段原子读，供事件回调/兼容 shim 使用） ----------
 * 视图层批量刷新仍推荐用 snapshot 一次性取一致快照；这些 getter 服务于
 * 仅读单个字段的高频事件回调，避免每次都全量 snapshot。 */
ui_channel_t osc_data_get_selected_channel(void);
float           osc_data_get_meas_value(ui_channel_t ch, int data_index);
uint16_t        osc_data_get_meas_types(ui_channel_t ch);
bool            osc_data_get_ch_enabled(ui_channel_t ch);
bool            osc_data_get_meas_modal_enabled(ui_channel_t ch);
float           osc_data_get_cursor_value(ui_channel_t ch, osc_cursor_data_t index);
bool            osc_data_get_cursor_enabled(ui_channel_t ch);
osc_axis_t          osc_data_get_cursor_axis(ui_channel_t ch, osc_cursor_t cursor_index);
float           osc_data_get_time_scale(void);
float           osc_data_get_time_offset(void);
float           osc_data_get_voltage_scale(ui_channel_t ch);
float           osc_data_get_voltage_offset(ui_channel_t ch);
bool            osc_data_get_waveform_enabled(ui_channel_t ch);
bool            osc_data_get_running(void);

/* ---------- setter（每次调用版本号自增） ---------- */
/* 测量栏 */
void osc_data_set_meas_value(ui_channel_t ch, int data_index, float value);
void osc_data_set_meas_types(ui_channel_t ch, uint16_t meas_types);
void osc_data_set_ch_enabled(ui_channel_t ch, bool enabled);
void osc_data_set_meas_modal_enabled(ui_channel_t ch, bool enabled);

/* 光标 */
void osc_data_set_cursor_value(ui_channel_t ch, osc_cursor_data_t index, float value);
void osc_data_set_cursor_axis(ui_channel_t ch, osc_cursor_t cursor_index, osc_axis_t axis);
void osc_data_set_cursor_enabled(ui_channel_t ch, bool enabled);

/* 波形标量参数 */
void osc_data_set_time_scale(float scale);
void osc_data_set_time_offset(float offset);
void osc_data_set_voltage_scale(ui_channel_t ch, float scale);
void osc_data_set_voltage_offset(ui_channel_t ch, float offset);
void osc_data_set_waveform_enabled(ui_channel_t ch, bool enabled);
void osc_data_set_running(bool running);

/* 通道选择 */
void osc_data_set_selected_channel(ui_channel_t channel);

/* ---------- 波形双缓冲（SPSC：生产者写 back，消费者读 front） ---------- */
/* 生产者独占 back buffer，写满后 commit 原子换页；消费者 acquire 取 front 指针+长度。 */
uint8_t *osc_data_waveform_back_buffer(ui_channel_t ch);
void     osc_data_waveform_commit(ui_channel_t ch, uint32_t len);
void     osc_data_waveform_acquire(ui_channel_t ch, const uint8_t **out, uint32_t *out_len);
uint32_t osc_data_waveform_version(void);

#endif /* OSC_DATA_H */
