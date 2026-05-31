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

    /* TEST 模式数据是开机时 build_lut 一次性建出的常量 LUT,后续不再变.
     * 早期实现每 33 ms 都做一次 memcpy + commit,触发 osc_data_waveform_version
     * 自增 → wave_display update_cb 整片重画(presenter_osc_wave_redraw 重算
     * 1180 个点 + 2 次 lv_line_set_points 失效 590×352 区域).即便用户什么都
     * 没动,后台都在 30 Hz 满速重画示波器,拖动 cursor 时会争抢 CPU/总线产生
     * 卡顿. 改成只 commit 一次:渲染管线只在真有数据变化时跑.
     *
     * 后果:改 voltage_scale / time_scale 后 wave 不会自动重画 —— 由
     * view_osc_wave_display_update 监听 OSC_GROUP_WAVE_PARAM 来补偿,
     * param 变化时主动 redraw wave. */
    static bool committed = false;
    if (committed) return;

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
    committed = true;
}

/* ADC 模式接通后,osc_wave_source_set_mode 被调到 OSC_SOURCE_ADC 时需要
 * 把上面的 committed 重置 —— 否则切回 TEST 模式不会再 commit. */
