#ifndef OSC_DATA_H
#define OSC_DATA_H

#include "common/ui_osc_meta.h"
#include <stdint.h>
#include <stdbool.h>

typedef enum {
    OSC_COUPLING_DC = 0,
    OSC_COUPLING_AC,
    OSC_COUPLING_GND,
    OSC_COUPLING_COUNT
} osc_coupling_t;

typedef enum {
    OSC_ACQUIRE_NORMAL = 0,
    OSC_ACQUIRE_PEAK,
    OSC_ACQUIRE_AVERAGE,
    OSC_ACQUIRE_COUNT
} osc_acquire_mode_t;

typedef enum {
    OSC_TRIGGER_MODE_AUTO = 0,
    OSC_TRIGGER_MODE_NORMAL,
    OSC_TRIGGER_MODE_SINGLE,
    OSC_TRIGGER_MODE_COUNT
} osc_trigger_mode_t;

typedef enum {
    OSC_TRIGGER_SOURCE_CH1 = 0,
    OSC_TRIGGER_SOURCE_CH2,
    OSC_TRIGGER_SOURCE_COUNT
} osc_trigger_source_t;

typedef enum {
    OSC_TRIGGER_SLOPE_RISING = 0,
    OSC_TRIGGER_SLOPE_FALLING,
    OSC_TRIGGER_SLOPE_COUNT
} osc_trigger_slope_t;

typedef enum {
    OSC_ACQ_STATUS_READY = 0,
    OSC_ACQ_STATUS_RUNNING,
    OSC_ACQ_STATUS_WAITING,
    OSC_ACQ_STATUS_FAILED
} osc_acq_status_t;

typedef struct {
    float    meas_value[UI_CH_COUNT][OSC_MEAS_BTN_COUNT];
    uint16_t meas_types[UI_CH_COUNT];
    bool     ch_enabled[UI_CH_COUNT];
    bool     meas_modal_enabled[UI_CH_COUNT];

    float      cursor_value[UI_CH_COUNT][OSC_CURSOR_DATA_COUNT];
    osc_axis_t cursor_axis[UI_CH_COUNT][OSC_CURSOR_COUNT];
    bool       cursor_enabled[UI_CH_COUNT];

    float time_scale;
    float time_offset;
    bool  display_window_enabled;
    uint32_t display_window_start;
    uint32_t display_window_len;
    float display_window_time_scale;
    float voltage_scale[UI_CH_COUNT];
    float voltage_offset[UI_CH_COUNT];
    bool  waveform_enabled[UI_CH_COUNT];
    bool  is_running;
    osc_acq_status_t acq_status;

    ui_channel_t selected_channel;

    osc_coupling_t       coupling[UI_CH_COUNT];
    bool                 probe_x10[UI_CH_COUNT];
    osc_acquire_mode_t   acquire_mode;
    osc_trigger_mode_t   trigger_mode;
    osc_trigger_source_t trigger_source;
    osc_trigger_slope_t  trigger_slope;
    float                trigger_level[UI_CH_COUNT];

    uint32_t version;
} osc_state_t;

typedef enum {
    OSC_GROUP_MEAS,
    OSC_GROUP_CURSOR,
    OSC_GROUP_WAVE_PARAM,
    OSC_GROUP_SELECTION,
    OSC_GROUP_TOOLBAR,
    OSC_GROUP_COUNT
} osc_group_t;

uint32_t osc_data_get_group_version(osc_group_t group);

void osc_data_init_once(void);
void osc_data_snapshot(osc_state_t *out);

ui_channel_t osc_data_get_selected_channel(void);
float           osc_data_get_meas_value(ui_channel_t ch, int data_index);
uint16_t        osc_data_get_meas_types(ui_channel_t ch);
bool            osc_data_get_ch_enabled(ui_channel_t ch);
bool            osc_data_get_meas_modal_enabled(ui_channel_t ch);
float           osc_data_get_cursor_value(ui_channel_t ch, osc_cursor_data_t index);
bool            osc_data_get_cursor_enabled(ui_channel_t ch);
osc_axis_t      osc_data_get_cursor_axis(ui_channel_t ch, osc_cursor_t cursor_index);
float           osc_data_get_time_scale(void);
float           osc_data_get_time_offset(void);
float           osc_data_get_voltage_scale(ui_channel_t ch);
float           osc_data_get_voltage_offset(ui_channel_t ch);
bool            osc_data_get_waveform_enabled(ui_channel_t ch);
bool            osc_data_get_running(void);
osc_acq_status_t    osc_data_get_acq_status(void);
osc_coupling_t       osc_data_get_coupling(ui_channel_t ch);
bool                 osc_data_get_probe_x10(ui_channel_t ch);
osc_acquire_mode_t   osc_data_get_acquire_mode(void);
osc_trigger_mode_t   osc_data_get_trigger_mode(void);
osc_trigger_source_t osc_data_get_trigger_source(void);
osc_trigger_slope_t  osc_data_get_trigger_slope(void);
float                osc_data_get_trigger_level(ui_channel_t ch);

void osc_data_set_meas_value(ui_channel_t ch, int data_index, float value);
void osc_data_set_meas_types(ui_channel_t ch, uint16_t meas_types);
void osc_data_set_ch_enabled(ui_channel_t ch, bool enabled);
void osc_data_set_meas_modal_enabled(ui_channel_t ch, bool enabled);

void osc_data_set_cursor_value(ui_channel_t ch, osc_cursor_data_t index, float value);
void osc_data_set_cursor_axis(ui_channel_t ch, osc_cursor_t cursor_index, osc_axis_t axis);
void osc_data_set_cursor_enabled(ui_channel_t ch, bool enabled);

void osc_data_set_time_scale(float scale);
void osc_data_set_time_offset(float offset);
void osc_data_set_display_window(uint32_t start, uint32_t len, float time_scale);
void osc_data_clear_display_window(void);
void osc_data_set_voltage_scale(ui_channel_t ch, float scale);
void osc_data_set_voltage_offset(ui_channel_t ch, float offset);
void osc_data_set_waveform_enabled(ui_channel_t ch, bool enabled);
void osc_data_set_running(bool running);
void osc_data_set_acq_status(osc_acq_status_t status);
void osc_data_set_coupling(ui_channel_t ch, osc_coupling_t coupling);
void osc_data_set_probe_x10(ui_channel_t ch, bool x10);
void osc_data_set_acquire_mode(osc_acquire_mode_t mode);
void osc_data_set_trigger_mode(osc_trigger_mode_t mode);
void osc_data_set_trigger_source(osc_trigger_source_t source);
void osc_data_set_trigger_slope(osc_trigger_slope_t slope);
void osc_data_set_trigger_level(ui_channel_t ch, float level);

void osc_data_set_selected_channel(ui_channel_t channel);

uint8_t *osc_data_waveform_back_buffer(ui_channel_t ch);
void     osc_data_waveform_commit(ui_channel_t ch, uint32_t len);
void     osc_data_waveform_acquire(ui_channel_t ch, const uint8_t **out, uint32_t *out_len);
uint32_t osc_data_waveform_version(void);

#endif /* OSC_DATA_H */
