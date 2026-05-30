#include "model_oscilloscope_waveform.h"
#include <math.h>

// 测试波形数据
static uint8_t test_data_ch1[TEST_DATA_LENGTH];
static uint8_t test_data_ch2[TEST_DATA_LENGTH];

// 初始化测试数据
static void init_test_data(void)
{
    for (int i = 0; i < TEST_DATA_LENGTH; i++) {
        // 通道1：正弦波
        float sin_val = 2.0f * sinf(2.0f * 3.14159f * 5.0f * i / DISPLAY_DATA_LENGTH) +
                       0.5f * sinf(2.0f * 3.14159f * 20.0f * i / DISPLAY_DATA_LENGTH);
        // 转换为0-255范围：-5V对应0，5V对应255
        test_data_ch1[i] = (uint8_t)((sin_val + 5.0f) / 10.0f * 255.0f);

        // 通道2：方波
        if (i % (DISPLAY_DATA_LENGTH / 10) < (DISPLAY_DATA_LENGTH / 20)) {
            test_data_ch2[i] = 0;
        } else {
            test_data_ch2[i] = 255;
        }
    }
}

void model_oscilloscope_waveform_init()
{
    init_test_data();
    // 设置测试数据
    osc_set_time_scale(0.1f);
    osc_set_time_offset(0.0f);
    osc_set_voltage_scale(CHANNEL_1, 0.5f);
    osc_set_voltage_scale(CHANNEL_2, 0.5f);
    osc_set_voltage_offset(CHANNEL_1, 0.0f);
    osc_set_voltage_offset(CHANNEL_2, 0.0f);
    osc_set_waveform_data(CHANNEL_1, test_data_ch1, TEST_DATA_LENGTH);
    osc_set_waveform_data(CHANNEL_2, test_data_ch2, TEST_DATA_LENGTH);
    osc_set_waveform_enabled(CHANNEL_1, true);
    osc_set_waveform_enabled(CHANNEL_2, true);
    osc_set_waveform_running(true);

}
