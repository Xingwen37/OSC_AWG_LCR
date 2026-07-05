#include "common/osc_format.h"

#include <stdio.h>

static float abs_float(float value)
{
    return value < 0.0f ? -value : value;
}

static bool nearly_zero(float value)
{
    return abs_float(value) < 1.0e-12f;
}

void osc_format_time(char *buf, size_t len, float seconds)
{
    float abs_value;

    if (buf == NULL || len == 0U) return;
    if (nearly_zero(seconds))
    {
        snprintf(buf, len, "0");
        return;
    }

    abs_value = abs_float(seconds);
    if (abs_value >= 1.0f)
    {
        snprintf(buf, len, "%.3gs", seconds);
    }
    else if (abs_value >= 0.001f)
    {
        snprintf(buf, len, "%.3gms", seconds * 1000.0f);
    }
    else if (abs_value >= 0.000001f)
    {
        snprintf(buf, len, "%.3gus", seconds * 1000000.0f);
    }
    else
    {
        snprintf(buf, len, "%.3gns", seconds * 1000000000.0f);
    }
}

void osc_format_voltage(char *buf, size_t len, float volts)
{
    float abs_value;

    if (buf == NULL || len == 0U) return;
    if (nearly_zero(volts))
    {
        snprintf(buf, len, "0");
        return;
    }

    abs_value = abs_float(volts);
    if (abs_value >= 1.0f)
    {
        snprintf(buf, len, "%.3gV", volts);
    }
    else
    {
        snprintf(buf, len, "%.3gmV", volts * 1000.0f);
    }
}

void osc_format_voltage_signed(char *buf, size_t len, float volts)
{
    char value[24];

    if (buf == NULL || len == 0U) return;
    if (nearly_zero(volts))
    {
        snprintf(buf, len, "0");
        return;
    }

    osc_format_voltage(value, sizeof(value), abs_float(volts));
    snprintf(buf, len, "%c%s", volts < 0.0f ? '-' : '+', value);
}

void osc_format_voltage_with_suffix(char *buf, size_t len, float volts, const char *suffix)
{
    char value[24];

    if (buf == NULL || len == 0U) return;
    osc_format_voltage(value, sizeof(value), volts);
    snprintf(buf, len, "%s%s", value, suffix != NULL ? suffix : "");
}

void osc_format_frequency(char *buf, size_t len, float hz)
{
    float abs_value;

    if (buf == NULL || len == 0U) return;
    if (nearly_zero(hz))
    {
        snprintf(buf, len, "0");
        return;
    }

    abs_value = abs_float(hz);
    if (abs_value >= 1000000.0f)
    {
        snprintf(buf, len, "%.3gMHz", hz / 1000000.0f);
    }
    else if (abs_value >= 1000.0f)
    {
        snprintf(buf, len, "%.3gkHz", hz / 1000.0f);
    }
    else
    {
        snprintf(buf, len, "%.3gHz", hz);
    }
}

void osc_format_percent(char *buf, size_t len, float percent)
{
    if (buf == NULL || len == 0U) return;
    snprintf(buf, len, "%.3g%%", percent);
}

void osc_format_scalar(char *buf, size_t len, float value)
{
    if (buf == NULL || len == 0U) return;
    snprintf(buf, len, "%.3g", value);
}
