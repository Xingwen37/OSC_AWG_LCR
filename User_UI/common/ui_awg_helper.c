#include "ui_awg_helper.h"

// 静态全局变量，仅在当前文件可见
static signal_widgets_global_t signal_widgets_global;

wave_type_t WAVE_TYPE[] = {
    {SINE_WAVE, "Sine"},
    {SQUARE_WAVE, "Square"},
    {TRIANGLE_WAVE, "Triangle"},
    {PULSE_WAVE, "Pulse"},
    {NOISE_WAVE, "Noise"}
};

signal_data_meta_t SIGNAL_DATA_META[] = {
    {MEASURE_TYPE_FREQ, "Freq"},
    {MEASURE_TYPE_VOLTAGE, "Vpp"},
    {MEASURE_TYPE_VOLTAGE, "Offset"}
};

// 信号生成器数据访问接口

/**
 * @brief 获取信号生成器全局数据指针
 * @return 信号生成器全局数据指针
 */
signal_widgets_global_t* awg_get_global_data(void)
{
    return &signal_widgets_global;
}

/**
 * @brief 获取指定通道的信号数据
 * @param channel 通道索引
 * @param data_type 数据类型
 * @return 对应的数据值
 */
float awg_get_data(channel_index_t channel, signal_data_index_t data_type)
{
    if (channel < 2 && data_type < signal_data_count) {
        return signal_widgets_global.bottom_signal_bar[channel].data[data_type];
    }
    return 0.0f;
}

/**
 * @brief 设置指定通道的信号数据
 * @param channel 通道索引
 * @param data_type 数据类型
 * @param value 要设置的数据值
 */
void awg_set_data(channel_index_t channel, signal_data_index_t data_type, float value)
{
    if (channel < 2 && data_type < signal_data_count) {
        signal_widgets_global.bottom_signal_bar[channel].data[data_type] = value;
    }
}

/**
 * @brief 获取指定通道的波形类型
 * @param channel 通道索引
 * @return 波形类型
 */
signal_wave_type_t awg_get_wave_type(channel_index_t channel)
{
    if (channel < 2) {
        return signal_widgets_global.bottom_signal_bar[channel].wave_type;
    }
    return WAVE_NONSE;
}

/**
 * @brief 设置指定通道的波形类型
 * @param channel 通道索引
 * @param wave_type 要设置的波形类型
 */
void awg_set_wave_type(channel_index_t channel, signal_wave_type_t wave_type)
{
    if (channel < 2) {
        signal_widgets_global.bottom_signal_bar[channel].wave_type = wave_type;
    }
}

/**
 * @brief 获取指定通道的使能状态
 * @param channel 通道索引
 * @return 使能状态（true为使能，false为禁用）
 */
bool awg_get_enabled(channel_index_t channel)
{
    if (channel < 2) {
        return signal_widgets_global.bottom_signal_bar[channel].is_enabled;
    }
    return false;
}

/**
 * @brief 设置指定通道的使能状态
 * @param channel 通道索引
 * @param enabled 使能状态（true为使能，false为禁用）
 */
void awg_set_enabled(channel_index_t channel, bool enabled)
{
    if (channel < 2) {
        signal_widgets_global.bottom_signal_bar[channel].is_enabled = enabled;
    }
}

/**
 * @brief 获取当前选中的通道
 * @return 当前选中的通道索引
 */
channel_index_t awg_get_selected_channel(void)
{
    return signal_widgets_global.channel;
}

/**
 * @brief 设置当前选中的通道
 * @param channel 要选中的通道索引
 */
void awg_set_selected_channel(channel_index_t channel)
{
    signal_widgets_global.channel = channel;
}
