#include "ui_geometry.h"
#include "ui_osc_types.h"
#include <math.h>

float ui_geom_px_to_time(int slider_px, float time_scale, float time_offset)
{
    return ((float)slider_px * 10.0f / WAVEFORM_WIDTH - 5.0f) / time_scale + time_offset;
}

float ui_geom_px_to_voltage(int slider_px, float v_scale, float v_offset)
{
    return ((float)slider_px * 10.0f / WAVEFORM_HEIGHT - 5.0f) / v_scale + v_offset;
}

float ui_geom_dx_to_freq(float dx_ms)
{
    return (fabsf(dx_ms) < 0.01f) ? 0.0f : 1000.0f / dx_ms;
}
