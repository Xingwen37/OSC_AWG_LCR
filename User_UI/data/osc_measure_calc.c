#include "data/osc_measure_calc.h"

#include "common/osc_voltage_map.h"
#include "data/osc_data.h"
#include <stdbool.h>
#include <stdint.h>

#define OSC_MEASURE_DISPLAY_POINTS       512.0f
#define OSC_MEASURE_GRID_DIVS            10.0f
#define OSC_MEASURE_MIN_VPP_CODE         8U

typedef struct {
    float min_v;
    float max_v;
    float avg_v;
    float vpp_v;
    uint32_t vpp_code;
    float threshold_mid;
    float threshold_low;
    float threshold_high;
} osc_measure_stats_t;

typedef struct {
    uint32_t wave_version;
    uint16_t meas_types[UI_CH_COUNT];
    bool probe_x10[UI_CH_COUNT];
    float time_scale;
    bool display_window_enabled;
    float display_window_time_scale;
} osc_measure_cache_t;

static osc_measure_cache_t s_cache;
static bool s_cache_valid = false;
volatile float g_osc_measure_debug_value[UI_CH_COUNT][OSC_MEAS_BTN_COUNT];

static float channel_sample_to_voltage(ui_channel_t ch, uint8_t sample, bool probe_x10)
{
    return osc_voltage_code_to_volts(ch, (int32_t)sample - 128, probe_x10);
}

static bool cache_matches(const osc_state_t *state, uint32_t wave_version)
{
    if (!s_cache_valid) return false;
    if (s_cache.wave_version != wave_version) return false;
    if (s_cache.time_scale != state->time_scale) return false;
    if (s_cache.display_window_enabled != state->display_window_enabled) return false;
    if (s_cache.display_window_time_scale != state->display_window_time_scale) return false;

    for (uint32_t ch = 0U; ch < UI_CH_COUNT; ch++) {
        if (s_cache.meas_types[ch] != state->meas_types[ch]) return false;
        if (s_cache.probe_x10[ch] != state->probe_x10[ch]) return false;
    }
    return true;
}

static void update_cache(const osc_state_t *state, uint32_t wave_version)
{
    s_cache.wave_version = wave_version;
    s_cache.time_scale = state->time_scale;
    s_cache.display_window_enabled = state->display_window_enabled;
    s_cache.display_window_time_scale = state->display_window_time_scale;
    for (uint32_t ch = 0U; ch < UI_CH_COUNT; ch++) {
        s_cache.meas_types[ch] = state->meas_types[ch];
        s_cache.probe_x10[ch] = state->probe_x10[ch];
    }
    s_cache_valid = true;
}

static bool calc_stats(ui_channel_t ch, const uint8_t *data, uint32_t len, bool probe_x10,
                       osc_measure_stats_t *stats)
{
    uint8_t min_sample = 255U;
    uint8_t max_sample = 0U;
    float sum = 0.0f;

    if (data == NULL || len == 0U || stats == NULL) return false;

    for (uint32_t i = 0U; i < len; i++) {
        uint8_t sample = data[i];
        if (sample < min_sample) min_sample = sample;
        if (sample > max_sample) max_sample = sample;
        sum += channel_sample_to_voltage(ch, sample, probe_x10);
    }

    stats->min_v = channel_sample_to_voltage(ch, min_sample, probe_x10);
    stats->max_v = channel_sample_to_voltage(ch, max_sample, probe_x10);
    stats->avg_v = sum / (float)len;
    stats->vpp_v = stats->max_v - stats->min_v;
    if (stats->vpp_v < 0.0f) stats->vpp_v = -stats->vpp_v;
    stats->vpp_code = max_sample > min_sample ? (uint32_t)(max_sample - min_sample) : 0U;
    stats->threshold_mid = (stats->min_v + stats->max_v) * 0.5f;
    stats->threshold_low = stats->min_v + stats->vpp_v * 0.1f;
    stats->threshold_high = stats->min_v + stats->vpp_v * 0.9f;
    return true;
}

static bool crossing_time(float y0, float y1, float threshold,
                          uint32_t index, float dt, float *time_s)
{
    float denom = y1 - y0;
    float frac;

    if (denom == 0.0f || time_s == NULL) return false;
    frac = (threshold - y0) / denom;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    *time_s = ((float)index + frac) * dt;
    return true;
}

static bool calc_frequency(ui_channel_t ch, const uint8_t *data, uint32_t len, bool probe_x10,
                           const osc_measure_stats_t *stats, float dt, float *freq)
{
    float prev_cross = 0.0f;
    float period_sum = 0.0f;
    uint32_t period_count = 0U;
    bool have_prev = false;

    if (freq == NULL) return false;
    if (data == NULL || len < 3U || stats == NULL ||
        stats->vpp_code < OSC_MEASURE_MIN_VPP_CODE || dt <= 0.0f) {
        return false;
    }

    for (uint32_t i = 0U; i + 1U < len; i++) {
        float y0 = channel_sample_to_voltage(ch, data[i], probe_x10);
        float y1 = channel_sample_to_voltage(ch, data[i + 1U], probe_x10);
        if (y0 < stats->threshold_mid && y1 >= stats->threshold_mid) {
            float cross;
            if (!crossing_time(y0, y1, stats->threshold_mid, i, dt, &cross)) continue;
            if (have_prev) {
                float period = cross - prev_cross;
                if (period > 0.0f) {
                    period_sum += period;
                    period_count++;
                }
            }
            prev_cross = cross;
            have_prev = true;
        }
    }

    if (period_count == 0U || period_sum <= 0.0f) return false;
    *freq = (float)period_count / period_sum;
    return true;
}

static bool calc_edge_time(ui_channel_t ch, const uint8_t *data, uint32_t len, bool probe_x10,
                           const osc_measure_stats_t *stats, float dt,
                           bool rising, float *edge_time)
{
    float start_threshold;
    float end_threshold;
    float start_time = 0.0f;
    float sum = 0.0f;
    uint32_t count = 0U;
    bool have_start = false;

    if (edge_time == NULL) return false;
    if (data == NULL || len < 3U || stats == NULL ||
        stats->vpp_code < OSC_MEASURE_MIN_VPP_CODE || dt <= 0.0f) {
        return false;
    }

    start_threshold = rising ? stats->threshold_low : stats->threshold_high;
    end_threshold = rising ? stats->threshold_high : stats->threshold_low;

    for (uint32_t i = 0U; i + 1U < len; i++) {
        float y0 = channel_sample_to_voltage(ch, data[i], probe_x10);
        float y1 = channel_sample_to_voltage(ch, data[i + 1U], probe_x10);
        if (rising) {
            if (!have_start && y0 < start_threshold && y1 >= start_threshold) {
                have_start = crossing_time(y0, y1, start_threshold, i, dt, &start_time);
            } else if (have_start && y0 < end_threshold && y1 >= end_threshold) {
                float end_time;
                if (crossing_time(y0, y1, end_threshold, i, dt, &end_time) &&
                    end_time > start_time) {
                    sum += end_time - start_time;
                    count++;
                }
                have_start = false;
            }
        } else {
            if (!have_start && y0 > start_threshold && y1 <= start_threshold) {
                have_start = crossing_time(y0, y1, start_threshold, i, dt, &start_time);
            } else if (have_start && y0 > end_threshold && y1 <= end_threshold) {
                float end_time;
                if (crossing_time(y0, y1, end_threshold, i, dt, &end_time) &&
                    end_time > start_time) {
                    sum += end_time - start_time;
                    count++;
                }
                have_start = false;
            }
        }
    }

    if (count == 0U) return false;
    *edge_time = sum / (float)count;
    return true;
}

static bool calc_duty(ui_channel_t ch, const uint8_t *data, uint32_t len, bool probe_x10,
                      const osc_measure_stats_t *stats, float *duty)
{
    uint32_t high_count = 0U;

    if (duty == NULL) return false;
    if (data == NULL || len == 0U || stats == NULL ||
        stats->vpp_code < OSC_MEASURE_MIN_VPP_CODE) {
        return false;
    }

    for (uint32_t i = 0U; i < len; i++) {
        if (channel_sample_to_voltage(ch, data[i], probe_x10) >= stats->threshold_mid) {
            high_count++;
        }
    }
    *duty = ((float)high_count * 100.0f) / (float)len;
    return true;
}

static void set_measure_value(ui_channel_t ch, int index, float value)
{
    if (ch < UI_CH_COUNT && index >= 0 && index < OSC_MEAS_BTN_COUNT) {
        g_osc_measure_debug_value[ch][index] = value;
    }
    osc_data_set_meas_value(ch, index, value);
}

static void set_or_zero(ui_channel_t ch, int index, bool ok, float value)
{
    set_measure_value(ch, index, ok ? value : 0.0f);
}

static void update_channel(ui_channel_t ch, const osc_state_t *state, float dt)
{
    const uint8_t *data = NULL;
    uint32_t len = 0U;
    uint16_t mask = state->meas_types[ch];
    osc_measure_stats_t stats;
    bool stats_ok;

    if (mask == OSC_MEAS_NONE) return;

    osc_data_waveform_acquire(ch, &data, &len);
    stats_ok = calc_stats(ch, data, len, state->probe_x10[ch], &stats);
    if (!stats_ok) {
        for (int i = 0; i < OSC_MEAS_BTN_COUNT; i++) {
            if ((mask & OSC_MEAS_META[i].mask) != 0U) {
                set_measure_value(ch, i, 0.0f);
            }
        }
        return;
    }

    if ((mask & OSC_MEAS_V_MIN) != 0U) {
        set_measure_value(ch, OSC_MEAS_BTN_V_MIN, stats.min_v);
    }
    if ((mask & OSC_MEAS_V_MAX) != 0U) {
        set_measure_value(ch, OSC_MEAS_BTN_V_MAX, stats.max_v);
    }
    if ((mask & OSC_MEAS_V_AVG) != 0U) {
        set_measure_value(ch, OSC_MEAS_BTN_V_AVG, stats.avg_v);
    }
    if ((mask & OSC_MEAS_V_PP) != 0U) {
        set_measure_value(ch, OSC_MEAS_BTN_V_PP, stats.vpp_v);
    }
    if ((mask & OSC_MEAS_FREQ) != 0U) {
        float freq = 0.0f;
        set_or_zero(ch, OSC_MEAS_BTN_FREQ,
                    calc_frequency(ch, data, len, state->probe_x10[ch], &stats, dt, &freq),
                    freq);
    }
    if ((mask & OSC_MEAS_UP_TIME) != 0U) {
        float rise = 0.0f;
        set_or_zero(ch, OSC_MEAS_BTN_UP_TIME,
                    calc_edge_time(ch, data, len, state->probe_x10[ch], &stats, dt, true, &rise),
                    rise);
    }
    if ((mask & OSC_MEAS_DOWN_TIME) != 0U) {
        float fall = 0.0f;
        set_or_zero(ch, OSC_MEAS_BTN_DOWN_TIME,
                    calc_edge_time(ch, data, len, state->probe_x10[ch], &stats, dt, false, &fall),
                    fall);
    }
    if ((mask & OSC_MEAS_DUTY) != 0U) {
        float duty = 0.0f;
        set_or_zero(ch, OSC_MEAS_BTN_DUTY,
                    calc_duty(ch, data, len, state->probe_x10[ch], &stats, &duty),
                    duty);
    }
}

void osc_measure_calc_update_if_needed(void)
{
    osc_state_t state;
    uint32_t wave_version;
    float time_scale;
    float dt;

    osc_data_snapshot(&state);
    if (state.meas_types[UI_CH_1] == OSC_MEAS_NONE &&
        state.meas_types[UI_CH_2] == OSC_MEAS_NONE) {
        update_cache(&state, osc_data_waveform_version());
        return;
    }

    wave_version = osc_data_waveform_version();
    if (cache_matches(&state, wave_version)) {
        return;
    }

    time_scale = state.display_window_enabled ?
                 state.display_window_time_scale :
                 state.time_scale;
    if (time_scale <= 0.0f) {
        time_scale = 1.0f;
    }
    dt = (time_scale * OSC_MEASURE_GRID_DIVS) / OSC_MEASURE_DISPLAY_POINTS;

    for (uint32_t ch = 0U; ch < UI_CH_COUNT; ch++) {
        update_channel((ui_channel_t)ch, &state, dt);
    }

    update_cache(&state, wave_version);
}
