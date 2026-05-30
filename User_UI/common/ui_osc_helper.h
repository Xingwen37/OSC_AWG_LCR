#ifndef UI_OSC_HELPER_H
#define UI_OSC_HELPER_H

#include "ui_conf.h"

#define WAVEFORM_WIDTH  590
#define WAVEFORM_HEIGHT 352
#define GRID_X_STEPS    10
#define GRID_Y_STEPS    8
#define TEST_DATA_LENGTH 8192
#define DISPLAY_DATA_LENGTH 1024

typedef enum {
    MEAS_NONE       = 0x0000,      // 0000 0000
    MEAS_FREQ       = (1 << 0),    // 0000 0001
    MEAS_V_MIN      = (1 << 1),    // 0000 0010
    MEAS_V_MAX      = (1 << 2),    // 0000 0100
    MEAS_V_AVG      = (1 << 3),    // 0000 1000
    MEAS_V_PP       = (1 << 4),    // 0001 0000
    MEAS_UPTIME     = (1 << 5),    // 0010 0000
    MEAS_DOWNTIME   = (1 << 6),    // 0100 0000
    MEAS_DUTY       = (1 << 7),    // 1000 0000
    MEAS_ALL        = 0xFFFF       // (辅助掩码，用于全选或校验)
} meas_type_bottom_measure_bar_t;

typedef struct
{
    meas_type_bottom_measure_bar_t mask; // 对应的掩码
    measure_type_t measure_type;
    const char *name;                    // 显示名称
} meas_meta_t;

extern meas_meta_t MEAS_META[];

 enum
{
     frequency,
     voltage_min,
     voltage_max,
     voltage_avg,
     peak_to_peak,
     up_time,
     down_time,
     duty,
     meas_btn_count
};

typedef struct {
    float data[meas_btn_count];
    uint16_t meas_types;
    bool is_enabled;
    bool modal_is_enabled;
} bottom_measure_bar_t;

typedef enum
{
    cursor_AX,
    cursor_AY,
    cursor_BX,
    cursor_BY,
    cursor_dX,
    cursor_dY,
    cursor_f,
    cursor_data_count
} cursor_data_index_t;

typedef enum
{
    CursorA,
    CursorB,
    cursor_index_count
} cursor_index_t;

typedef enum
{
    X,
    Y
} axis_t;

typedef struct {
    float data[cursor_data_count];
    axis_t axis[cursor_index_count];
    bool is_enabled;
} cursor_t;

typedef struct
{
    measure_type_t measure_type; 
    const char *name;
} cursor_meta;

typedef struct {
    int32_t position;
    float scale;
    bool is_fine_tune;
} vertical_t;

typedef struct {
    int32_t position;
    float scale;
    bool is_fine_tune;
} horizontal_t;

typedef enum {
    trigger_auto,
    trigger_normal,
    trigger_single
} trigger_mode_t;

typedef enum {
    Rising,
    Falling,
    Any
}trigger_slope_t;

typedef struct {
    trigger_mode_t trigger_mode;
    trigger_slope_t trigger_slope;
    float trigger_level_mV;
    bool is_force;
} trigger_t;

// 波形数据结构
typedef struct {
    uint8_t *data;
    uint32_t length;
    uint32_t color;
    bool is_enabled;
} waveform_channel_t;

typedef struct {
    waveform_channel_t channels[CHANNEL_COUNT];
    float time_scale;
    float voltage_scale[CHANNEL_COUNT];
    float voltage_offset[CHANNEL_COUNT];
    float time_offset;
    bool is_running;
} waveform_t;

typedef struct {
    bottom_measure_bar_t bottom_measure_bar[CHANNEL_COUNT];
    cursor_t cursor[CHANNEL_COUNT];
    waveform_t waveform;
    channel_index_t channel;
} measure_widgets_global_t;

enum Quick_actions
{
    AUTO,
    SINGLE,
    RUN_STOP,
    CLEAR,
    DEFAULT,
    quick_actions_count
};


extern cursor_meta CURSOR_META[];

#define MEAS_ENABLE(ch, mask)   ((ch)->meas_types |= (mask))
#define MEAS_DISABLE(ch, mask)  ((ch)->meas_types &= ~(mask))
#define MEAS_CHECK(ch, mask)    (((ch)->meas_types & (mask)) == 0x0000)

/* ---------- 全局数据访问 ---------- */
measure_widgets_global_t* osc_get_global_data(void);

/* ---------- 通道通用属性 ---------- */
channel_index_t osc_get_selected_channel(void);
void        osc_set_selected_channel(channel_index_t channel);
uint32_t    osc_get_selected_channel_color(void);
uint32_t    osc_get_selected_channel_color_dim(void);

/* ---------- 测量数据（bottom_measure_bar） ---------- */
float       osc_get_data(channel_index_t channel, int data_index);
void        osc_set_data(channel_index_t channel, int data_index, float value);
uint16_t    osc_get_meas_types(channel_index_t channel);
void        osc_set_meas_types(channel_index_t channel, uint16_t meas_types);
bool        osc_get_enabled(channel_index_t channel);
void        osc_set_enabled(channel_index_t channel, bool enabled);
bool        osc_get_meas_modal_enabled(channel_index_t channel);
void        osc_set_meas_modal_enabled(channel_index_t channel, bool enabled);

/* ---------- 光标（cursor） ---------- */
bool        osc_get_cursor_enabled(channel_index_t channel);
void        osc_set_cursor_enabled(channel_index_t channel, bool enabled);
float       osc_get_cursor_data(channel_index_t channel, cursor_data_index_t index);
void        osc_set_cursor_data(channel_index_t channel, cursor_data_index_t index, float value);
axis_t      osc_get_cursor_axis(channel_index_t channel, cursor_index_t cursor_index);
void        osc_set_cursor_axis(channel_index_t channel, cursor_index_t cursor_index, axis_t axis);

/* ---------- 波形（waveform） ---------- */
uint8_t*    osc_get_waveform_data(channel_index_t channel);
void        osc_set_waveform_data(channel_index_t channel, uint8_t *data, uint32_t length);
uint32_t    osc_get_waveform_length(channel_index_t channel);
bool        osc_get_waveform_enabled(channel_index_t channel);
void        osc_set_waveform_enabled(channel_index_t channel, bool enabled);
float       osc_get_time_scale(void);
void        osc_set_time_scale(float scale);
float       osc_get_voltage_scale(channel_index_t channel);
void        osc_set_voltage_scale(channel_index_t channel, float scale);
float       osc_get_voltage_offset(channel_index_t channel);
void        osc_set_voltage_offset(channel_index_t channel, float offset);
float       osc_get_time_offset(void);
void        osc_set_time_offset(float offset);
bool        osc_get_waveform_running(void);
void        osc_set_waveform_running(bool running);

#endif /* UI_OSC_HELPER_H */
