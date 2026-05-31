#include "data/osc_wave_source.h"
#include "data/osc_data.h"
#include "common/ui_osc_meta.h"

#include <math.h>
#include <string.h>
#include <stdbool.h>

static uint8_t s_lut_ch1[OSC_TEST_DATA_LEN];
static uint8_t s_lut_ch2[OSC_TEST_DATA_LEN];
static osc_source_mode_t s_mode = OSC_SOURCE_TEST;
static bool s_inited = false;

static void build_lut(void)
{
    for (int i = 0; i < OSC_TEST_DATA_LEN; i++) {
        float sin_val = 2.0f * sinf(2.0f * 3.14159f * 5.0f  * i / OSC_DISPLAY_DATA_LEN) +
                        0.5f * sinf(2.0f * 3.14159f * 20.0f * i / OSC_DISPLAY_DATA_LEN);
        s_lut_ch1[i] = (uint8_t)((sin_val + 5.0f) / 10.0f * 255.0f);

        if (i % (OSC_DISPLAY_DATA_LEN / 10) < (OSC_DISPLAY_DATA_LEN / 20)) {
            s_lut_ch2[i] = 0;
        } else {
            s_lut_ch2[i] = 255;
        }
    }
}

void osc_wave_source_init(void)
{
    if (s_inited) return;
    s_inited = true;
    build_lut();
}

void osc_wave_source_set_mode(osc_source_mode_t mode)
{
    if (mode >= OSC_SOURCE_COUNT) return;
    s_mode = mode;
}

void osc_wave_source_tick(void)
{
    if (s_mode != OSC_SOURCE_TEST) return;  /* ADC 模式由 DMA 中断 commit，tick 不做事 */

    uint8_t *back1 = osc_data_waveform_back_buffer(UI_CH_1);
    uint8_t *back2 = osc_data_waveform_back_buffer(UI_CH_2);
    if (back1) {
        memcpy(back1, s_lut_ch1, OSC_TEST_DATA_LEN);
        osc_data_waveform_commit(UI_CH_1, OSC_TEST_DATA_LEN);
    }
    if (back2) {
        memcpy(back2, s_lut_ch2, OSC_TEST_DATA_LEN);
        osc_data_waveform_commit(UI_CH_2, OSC_TEST_DATA_LEN);
    }
}
