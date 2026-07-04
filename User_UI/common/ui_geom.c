#include "ui_geom.h"
#include "ui_osc_meta.h"  /* OSC_WAVE_AREA_W / OSC_WAVE_AREA_H */

/* 像素 → 时间(ms)：波形区横向 10 格，中心为 0，左右各 5 格。
 * 原式：(px * 10 / OSC_WAVE_AREA_W - 5) / time_scale + time_offset */
float ui_geom_px_to_time(int slider_px, float time_scale, float time_offset)
{
    if (time_scale <= 0.0f) time_scale = 0.00001f;
    return ((slider_px * 10.0f / OSC_WAVE_AREA_W - 5.0f) * time_scale + time_offset) * 1000.0f;
}

/* 像素 → 电压(V)：波形区纵向 8 格语义沿用原式（10 格归一），中心为 0。
 * 原式：(px * 10 / OSC_WAVE_AREA_H - 5) / v_scale + v_offset */
float ui_geom_px_to_voltage(int slider_px, float v_scale, float v_offset)
{
    if (v_scale == 0.0f) v_scale = 1.0f;
    return (slider_px * 10.0f / OSC_WAVE_AREA_H - 5.0f) * v_scale - v_offset;
}

/* 时间差 dX(ms) → 频率(Hz)：f = 1000 / dX */
float ui_geom_dx_to_freq(float dx_ms)
{
    if (dx_ms == 0.0f) return 0.0f;
    return 1000.0f / dx_ms;
}
