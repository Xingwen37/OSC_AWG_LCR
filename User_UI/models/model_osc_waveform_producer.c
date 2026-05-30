#include "model_osc_waveform_producer.h"
#include "data/osc_data.h"
#include <math.h>

void model_osc_waveform_producer_init(void)
{
    osc_data_set_time_scale(0.1f);
    osc_data_set_time_offset(0.0f);
    osc_data_set_voltage_scale(CHANNEL_1, 0.5f);
    osc_data_set_voltage_scale(CHANNEL_2, 0.5f);
    osc_data_set_voltage_offset(CHANNEL_1, 0.0f);
    osc_data_set_voltage_offset(CHANNEL_2, 0.0f);

    /* 一次性把测试数据灌进 back-buffer 并 commit。生产者实际是 ADC，
     * 这里 PC 仿真把它当成静态数据源——commit 后 front 就是这份数据。 */
    uint8_t *back_ch1 = osc_data_waveform_back_buffer(CHANNEL_1);
    uint8_t *back_ch2 = osc_data_waveform_back_buffer(CHANNEL_2);
    for (int i = 0; i < TEST_DATA_LENGTH; i++) {
        float sin_val = 2.0f * sinf(2.0f * 3.14159f * 5.0f  * i / DISPLAY_DATA_LENGTH) +
                        0.5f * sinf(2.0f * 3.14159f * 20.0f * i / DISPLAY_DATA_LENGTH);
        back_ch1[i] = (uint8_t)((sin_val + 5.0f) / 10.0f * 255.0f);
        back_ch2[i] = (i % (DISPLAY_DATA_LENGTH / 10) < (DISPLAY_DATA_LENGTH / 20)) ? 0 : 255;
    }
    osc_data_waveform_commit(CHANNEL_1, TEST_DATA_LENGTH);
    osc_data_waveform_commit(CHANNEL_2, TEST_DATA_LENGTH);

    osc_data_set_waveform_enabled(CHANNEL_1, true);
    osc_data_set_waveform_enabled(CHANNEL_2, true);
    osc_data_set_acquiring(true);
}

void model_osc_waveform_producer_update(void)
{
    /* 占位：实机生产者写 back-buffer + commit；PC 仿真当前不周期重生 */
}
