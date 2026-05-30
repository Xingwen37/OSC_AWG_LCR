#include "ui_osc_helper.h"

// 静态全局变量，仅在当前文件可见
static measure_widgets_global_t measure_widgets_global;

// 初始化函数
static void init_osc_helper(void)
{
    // 初始化缩放因子为默认值1.0f
    measure_widgets_global.waveform.time_scale = 1.0f;
    measure_widgets_global.waveform.voltage_scale[CHANNEL_1] = 1.0f;
    measure_widgets_global.waveform.voltage_scale[CHANNEL_2] = 1.0f;

    // 初始化偏移量为默认值0.0f
    measure_widgets_global.waveform.time_offset = 0.0f;
    measure_widgets_global.waveform.voltage_offset[CHANNEL_1] = 0.0f;
    measure_widgets_global.waveform.voltage_offset[CHANNEL_2] = 0.0f;

    // 初始化默认通道
    measure_widgets_global.channel = CHANNEL_1;
}

// 确保初始化只执行一次
static bool initialized = false;
static void ensure_initialized(void)
{
    if (!initialized) {
        init_osc_helper();
        initialized = true;
    }
}

meas_meta_t MEAS_META[] = {
    {MEAS_FREQ,MEASURE_TYPE_FREQ, "Freq"},
    {MEAS_V_MIN,MEASURE_TYPE_VOLTAGE, "Min"},
    {MEAS_V_MAX,MEASURE_TYPE_VOLTAGE, "Max"},
    {MEAS_V_AVG,MEASURE_TYPE_VOLTAGE, "Avg"},
    {MEAS_V_PP,MEASURE_TYPE_VOLTAGE, "Vpp"},
    {MEAS_UPTIME,MEASURE_TYPE_TIME, "Up Time"},
    {MEAS_DOWNTIME,MEASURE_TYPE_TIME, "Down Time"},
    {MEAS_DUTY,MEASURE_TYPE_PERCENTAGE, "Duty"}
};

cursor_meta CURSOR_META[] = {
    {MEASURE_TYPE_TIME, "AX" },
    {MEASURE_TYPE_VOLTAGE, "AY" },
    {MEASURE_TYPE_TIME, "BX" },
    {MEASURE_TYPE_VOLTAGE, "BY" },
    {MEASURE_TYPE_TIME, "dX" },
    {MEASURE_TYPE_VOLTAGE, "dY" },
    {MEASURE_TYPE_FREQ, "1/dX"}
};

// 全局数据
measure_widgets_global_t* osc_get_global_data(void)
{
    return &measure_widgets_global;
}

// 通道选择
channel_index_t osc_get_selected_channel(void)
{
    return measure_widgets_global.channel;
}

void osc_set_selected_channel(channel_index_t channel)
{
    measure_widgets_global.channel = channel;
}

uint32_t osc_get_selected_channel_color(void)
{
    if (measure_widgets_global.channel == CHANNEL_NONE)
        return UI_COLOR_BTN_DIM;
    return measure_widgets_global.channel == CHANNEL_1 ? UI_OSC_COLOR_CH1 : UI_OSC_COLOR_CH2;
}

uint32_t osc_get_selected_channel_color_dim(void)
{
    if (measure_widgets_global.channel == CHANNEL_NONE)
        return UI_COLOR_BTN_DIM;
    return measure_widgets_global.channel == CHANNEL_1 ? UI_OSC_COLOR_CH1_DIM : UI_OSC_COLOR_CH2_DIM;
}

// 测量数据
float osc_get_data(channel_index_t channel, int data_index)
{
    if (channel < 2 && data_index < meas_btn_count)
        return measure_widgets_global.bottom_measure_bar[channel].data[data_index];
    return 0.0f;
}

void osc_set_data(channel_index_t channel, int data_index, float value)
{
    if (channel < 2 && data_index < meas_btn_count)
        measure_widgets_global.bottom_measure_bar[channel].data[data_index] = value;
}

uint16_t osc_get_meas_types(channel_index_t channel)
{
    if (channel < 2)
        return measure_widgets_global.bottom_measure_bar[channel].meas_types;
    return 0;
}

void osc_set_meas_types(channel_index_t channel, uint16_t meas_types)
{
    if (channel < 2)
        measure_widgets_global.bottom_measure_bar[channel].meas_types = meas_types;
}

bool osc_get_enabled(channel_index_t channel)
{
    if (channel < 2)
        return measure_widgets_global.bottom_measure_bar[channel].is_enabled;
    return false;
}

void osc_set_enabled(channel_index_t channel, bool enabled)
{
    if (channel < 2)
        measure_widgets_global.bottom_measure_bar[channel].is_enabled = enabled;
}

bool osc_get_meas_modal_enabled(channel_index_t channel)
{
    if (channel < CHANNEL_COUNT)
        return measure_widgets_global.bottom_measure_bar[channel].modal_is_enabled;
    return false;
}

void osc_set_meas_modal_enabled(channel_index_t channel, bool enabled)
{
    if (channel < CHANNEL_COUNT)
        measure_widgets_global.bottom_measure_bar[channel].modal_is_enabled = enabled;
}

// 游标
bool osc_get_cursor_enabled(channel_index_t channel)
{
    if (channel < CHANNEL_COUNT)
        return measure_widgets_global.cursor[channel].is_enabled;
    return false;
}

void osc_set_cursor_enabled(channel_index_t channel, bool enabled)
{
    if (channel < CHANNEL_COUNT)
        measure_widgets_global.cursor[channel].is_enabled = enabled;
}

void osc_set_cursor_data(channel_index_t channel, cursor_data_index_t index, float value)
{
    measure_widgets_global.cursor[channel].data[index] = value;
}

float osc_get_cursor_data(channel_index_t channel, cursor_data_index_t index)
{
    return measure_widgets_global.cursor[channel].data[index];
}

void osc_set_cursor_axis(channel_index_t channel, cursor_index_t cursor_index, axis_t axis)
{
    if (cursor_index < cursor_index_count)
        measure_widgets_global.cursor[channel].axis[cursor_index] = axis;
}

axis_t osc_get_cursor_axis(channel_index_t channel, cursor_index_t cursor_index)
{
    if (cursor_index < cursor_index_count)
        return measure_widgets_global.cursor[channel].axis[cursor_index];
    return X;
}


// 波形数据
uint8_t* osc_get_waveform_data(channel_index_t channel)
{
    if (channel < CHANNEL_COUNT)
        return measure_widgets_global.waveform.channels[channel].data;
    return NULL;
}

void osc_set_waveform_data(channel_index_t channel, uint8_t *data, uint32_t length)
{
    if (channel < CHANNEL_COUNT) {
        measure_widgets_global.waveform.channels[channel].data   = data;
        measure_widgets_global.waveform.channels[channel].length = length;
    }
}

uint32_t osc_get_waveform_length(channel_index_t channel)
{
    if (channel < CHANNEL_COUNT)
        return measure_widgets_global.waveform.channels[channel].length;
    return 0;
}

bool osc_get_waveform_enabled(channel_index_t channel)
{
    if (channel < CHANNEL_COUNT)
        return measure_widgets_global.waveform.channels[channel].is_enabled;
    return false;
}

void osc_set_waveform_enabled(channel_index_t channel, bool enabled)
{
    if (channel < CHANNEL_COUNT)
        measure_widgets_global.waveform.channels[channel].is_enabled = enabled;
}

bool osc_get_waveform_running(void)
{
    return measure_widgets_global.waveform.is_running;
}

void osc_set_waveform_running(bool running)
{
    measure_widgets_global.waveform.is_running = running;
}

// 时基
float osc_get_time_scale(void)
{
    ensure_initialized();
    return measure_widgets_global.waveform.time_scale;
}

void osc_set_time_scale(float scale)
{
    ensure_initialized();
    measure_widgets_global.waveform.time_scale = scale;
}

float osc_get_time_offset(void)
{
    ensure_initialized();
    return measure_widgets_global.waveform.time_offset;
}

void osc_set_time_offset(float offset)
{
    ensure_initialized();
    measure_widgets_global.waveform.time_offset = offset;
}

// 幅度
float osc_get_voltage_scale(channel_index_t channel)
{
    ensure_initialized();
    if (channel < CHANNEL_COUNT)
        return measure_widgets_global.waveform.voltage_scale[channel];
    return 1.0f;
}

void osc_set_voltage_scale(channel_index_t channel, float scale)
{
    ensure_initialized();
    if (channel < CHANNEL_COUNT)
        measure_widgets_global.waveform.voltage_scale[channel] = scale;
}

float osc_get_voltage_offset(channel_index_t channel)
{
    ensure_initialized();
    if (channel < CHANNEL_COUNT)
        return measure_widgets_global.waveform.voltage_offset[channel];
    return 0.0f;
}

void osc_set_voltage_offset(channel_index_t channel, float offset)
{
    ensure_initialized();
    if (channel < CHANNEL_COUNT)
        measure_widgets_global.waveform.voltage_offset[channel] = offset;
}
