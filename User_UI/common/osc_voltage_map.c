#include "common/osc_voltage_map.h"

typedef struct {
    float gain;
    float offset;
} osc_voltage_linear_cal_t;

/* X10 front-end calibration. Update these values from tools/osc_x10_calibrate.py
 * after collecting board-specific data. The default keeps the measured +140 mV
 * x10 offset compensation used before calibration. */
static const osc_voltage_linear_cal_t s_x10_cal[UI_CH_COUNT] = {
    [UI_CH_1] = {1.03171417f, -0.15217781f},
    [UI_CH_2] = {1.02805504f, -0.08995481f},
};

static int32_t clamp_adc_code(float value)
{
    if (value < -128.0f) return -128;
    if (value > 127.0f) return 127;
    return (int32_t)(value >= 0.0f ? value + 0.5f : value - 0.5f);
}

float osc_voltage_code_to_volts(ui_channel_t ch, int32_t code, bool probe_x10)
{
    float full_scale = probe_x10 ? OSC_VOLTAGE_X10_FULL_SCALE_VOLTS :
                                   OSC_VOLTAGE_X1_FULL_SCALE_VOLTS;
    float raw = ((float)code * full_scale) / 128.0f;

    if (!probe_x10)
    {
        return raw;
    }
    if (ch >= UI_CH_COUNT)
    {
        ch = UI_CH_1;
    }
    return raw * s_x10_cal[ch].gain + s_x10_cal[ch].offset;
}

int32_t osc_voltage_volts_to_code(ui_channel_t ch, float voltage, bool probe_x10)
{
    float raw_voltage = voltage;
    float full_scale = probe_x10 ? OSC_VOLTAGE_X10_FULL_SCALE_VOLTS :
                                   OSC_VOLTAGE_X1_FULL_SCALE_VOLTS;
    float code;

    if (probe_x10)
    {
        if (ch >= UI_CH_COUNT)
        {
            ch = UI_CH_1;
        }
        if (s_x10_cal[ch].gain != 0.0f)
        {
            raw_voltage = (voltage - s_x10_cal[ch].offset) / s_x10_cal[ch].gain;
        }
    }

    code = raw_voltage * (128.0f / full_scale);
    return clamp_adc_code(code);
}
