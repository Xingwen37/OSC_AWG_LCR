#ifndef UI_AWG_HELPER_H
#define UI_AWG_HELPER_H

#include "ui_conf.h"

typedef enum
{
    Frequency = 0,
    Peak_to_peak,
    Offset,
    signal_data_count
} signal_data_index_t;

typedef enum
{
    WAVE_NONSE = 0xFF,
    SINE_WAVE = 0,
    SQUARE_WAVE,
    TRIANGLE_WAVE,
    PULSE_WAVE,
    NOISE_WAVE,
    WAVE_COUNT
} signal_wave_type_t;

typedef struct
{
    signal_wave_type_t wave_type;
    const char *name;
} wave_type_t;

typedef struct
{
    measure_type_t measure_type;
    const char *name;
} signal_data_meta_t;

extern signal_data_meta_t SIGNAL_DATA_META[];
extern wave_type_t WAVE_TYPE[];

typedef struct {
    float data[signal_data_count];
    signal_wave_type_t wave_type;
    bool is_enabled;
} bottom_signal_bar_t;

typedef struct {
    bottom_signal_bar_t bottom_signal_bar[2];
    channel_index_t channel;
} signal_widgets_global_t;

// 信号生成器数据访问接口声明

/**
 * @brief 获取信号生成器全局数据指针
 * @return 信号生成器全局数据指针
 */
signal_widgets_global_t* awg_get_global_data(void);

/**
 * @brief 获取指定通道的信号数据
 * @param channel 通道索引
 * @param data_type 数据类型
 * @return 对应的数据值
 */
float awg_get_data(channel_index_t channel, signal_data_index_t data_type);

/**
 * @brief 设置指定通道的信号数据
 * @param channel 通道索引
 * @param data_type 数据类型
 * @param value 要设置的数据值
 */
void awg_set_data(channel_index_t channel, signal_data_index_t data_type, float value);

/**
 * @brief 获取指定通道的波形类型
 * @param channel 通道索引
 * @return 波形类型
 */
signal_wave_type_t awg_get_wave_type(channel_index_t channel);

/**
 * @brief 设置指定通道的波形类型
 * @param channel 通道索引
 * @param wave_type 要设置的波形类型
 */
void awg_set_wave_type(channel_index_t channel, signal_wave_type_t wave_type);

/**
 * @brief 获取指定通道的使能状态
 * @param channel 通道索引
 * @return 使能状态（true为使能，false为禁用）
 */
bool awg_get_enabled(channel_index_t channel);

/**
 * @brief 设置指定通道的使能状态
 * @param channel 通道索引
 * @param enabled 使能状态（true为使能，false为禁用）
 */
void awg_set_enabled(channel_index_t channel, bool enabled);

/**
 * @brief 获取当前选中的通道
 * @return 当前选中的通道索引
 */
channel_index_t awg_get_selected_channel(void);

/**
 * @brief 设置当前选中的通道
 * @param channel 要选中的通道索引
 */
void awg_set_selected_channel(channel_index_t channel);

#endif /* UI_AWG_HELPER_H */
