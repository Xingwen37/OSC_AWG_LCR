#include "data/osc_data.h"
#include "data/ui_sync.h"

static osc_state_t s_state;
static bool s_inited;

/* 波形 SPSC 双缓冲（生产者写 back，消费者读 front） */
static uint8_t  s_wave_buf_a[CHANNEL_COUNT][TEST_DATA_LENGTH];
static uint8_t  s_wave_buf_b[CHANNEL_COUNT][TEST_DATA_LENGTH];
static uint8_t *s_wave_back[CHANNEL_COUNT];
static uint8_t *s_wave_front[CHANNEL_COUNT];
static uint32_t s_wave_front_len[CHANNEL_COUNT];
static uint32_t s_wave_version;

void osc_data_init_once(void)
{
    if (s_inited) return;
    s_inited = true;

    s_state.time_scale = 1.0f;
    s_state.time_offset = 0.0f;
    for (int ch = 0; ch < CHANNEL_COUNT; ch++) {
        s_state.voltage_scale[ch] = 1.0f;
        s_state.voltage_offset[ch] = 0.0f;
        s_state.waveform_enabled[ch] = false;
        s_wave_back[ch]      = s_wave_buf_a[ch];
        s_wave_front[ch]     = s_wave_buf_b[ch];
        s_wave_front_len[ch] = 0;
    }
    s_state.selected_channel = CHANNEL_1;
    s_state.is_acquiring = false;
    s_state.version = 1;
    s_wave_version  = 0;
}

void osc_data_snapshot(osc_state_t *out)
{
    UI_LOCK();
    *out = s_state;
    UI_UNLOCK();
}

uint32_t osc_data_get_version(void)
{
    return UI_ATOMIC_LOAD_U32(&s_state.version);
}

void osc_data_set_cursor_value(channel_index_t ch, cursor_data_index_t idx, float v)
{
    if (ch >= CHANNEL_COUNT || idx >= cursor_data_count) return;
    UI_LOCK();
    s_state.cursor_value[ch][idx] = v;
    s_state.version++;
    UI_UNLOCK();
}

void osc_data_set_cursor_axis(channel_index_t ch, cursor_index_t cursor_idx, axis_t axis)
{
    if (ch >= CHANNEL_COUNT || cursor_idx >= cursor_index_count) return;
    UI_LOCK();
    s_state.cursor_axis[ch][cursor_idx] = axis;
    s_state.version++;
    UI_UNLOCK();
}

void osc_data_set_cursor_enabled(channel_index_t ch, bool enabled)
{
    if (ch >= CHANNEL_COUNT) return;
    UI_LOCK();
    s_state.cursor_enabled[ch] = enabled;
    s_state.version++;
    UI_UNLOCK();
}

void osc_data_set_meas_value(channel_index_t ch, int meas_idx, float v)
{
    if (ch >= CHANNEL_COUNT || meas_idx < 0 || meas_idx >= OSC_MEAS_IDX_COUNT) return;
    UI_LOCK();
    s_state.meas_data[ch][meas_idx] = v;
    s_state.version++;
    UI_UNLOCK();
}

void osc_data_set_meas_types(channel_index_t ch, uint16_t meas_types)
{
    if (ch >= CHANNEL_COUNT) return;
    UI_LOCK();
    s_state.meas_types[ch] = meas_types;
    s_state.version++;
    UI_UNLOCK();
}

void osc_data_set_meas_bar_enabled(channel_index_t ch, bool enabled)
{
    if (ch >= CHANNEL_COUNT) return;
    UI_LOCK();
    s_state.meas_bar_enabled[ch] = enabled;
    s_state.version++;
    UI_UNLOCK();
}

void osc_data_set_meas_modal_enabled(channel_index_t ch, bool enabled)
{
    if (ch >= CHANNEL_COUNT) return;
    UI_LOCK();
    s_state.meas_modal_enabled[ch] = enabled;
    s_state.version++;
    UI_UNLOCK();
}

void osc_data_set_time_scale(float scale)
{
    UI_LOCK();
    s_state.time_scale = scale;
    s_state.version++;
    UI_UNLOCK();
}

void osc_data_set_time_offset(float offset)
{
    UI_LOCK();
    s_state.time_offset = offset;
    s_state.version++;
    UI_UNLOCK();
}

void osc_data_set_voltage_scale(channel_index_t ch, float scale)
{
    if (ch >= CHANNEL_COUNT) return;
    UI_LOCK();
    s_state.voltage_scale[ch] = scale;
    s_state.version++;
    UI_UNLOCK();
}

void osc_data_set_voltage_offset(channel_index_t ch, float offset)
{
    if (ch >= CHANNEL_COUNT) return;
    UI_LOCK();
    s_state.voltage_offset[ch] = offset;
    s_state.version++;
    UI_UNLOCK();
}

void osc_data_set_selected_channel(channel_index_t ch)
{
    UI_LOCK();
    s_state.selected_channel = ch;
    s_state.version++;
    UI_UNLOCK();
}

void osc_data_set_acquiring(bool is_acquiring)
{
    UI_LOCK();
    s_state.is_acquiring = is_acquiring;
    s_state.version++;
    UI_UNLOCK();
}

void osc_data_set_waveform_enabled(channel_index_t ch, bool enabled)
{
    if (ch >= CHANNEL_COUNT) return;
    UI_LOCK();
    s_state.waveform_enabled[ch] = enabled;
    s_state.version++;
    UI_UNLOCK();
}

uint8_t* osc_data_waveform_back_buffer(channel_index_t ch)
{
    if (ch >= CHANNEL_COUNT) return NULL;
    return s_wave_back[ch];
}

void osc_data_waveform_commit(channel_index_t ch, uint32_t len)
{
    if (ch >= CHANNEL_COUNT) return;
    if (len > TEST_DATA_LENGTH) len = TEST_DATA_LENGTH;
    UI_LOCK();
    uint8_t *tmp = s_wave_front[ch];
    s_wave_front[ch] = s_wave_back[ch];
    s_wave_back[ch]  = tmp;
    s_wave_front_len[ch] = len;
    UI_UNLOCK();
    UI_ATOMIC_INC_U32(&s_wave_version);
}

void osc_data_waveform_acquire(channel_index_t ch, const uint8_t **out, uint32_t *out_len)
{
    if (ch >= CHANNEL_COUNT) { *out = NULL; *out_len = 0; return; }
    UI_LOCK();
    *out     = s_wave_front[ch];
    *out_len = s_wave_front_len[ch];
    UI_UNLOCK();
}

uint32_t osc_data_waveform_version(void)
{
    return UI_ATOMIC_LOAD_U32(&s_wave_version);
}

uint32_t osc_data_channel_color(channel_index_t ch)
{
    if (ch == CHANNEL_NONE) return UI_COLOR_BTN_DIM;
    return ch == CHANNEL_1 ? UI_OSC_COLOR_CH1 : UI_OSC_COLOR_CH2;
}

uint32_t osc_data_channel_color_dim(channel_index_t ch)
{
    if (ch == CHANNEL_NONE) return UI_COLOR_BTN_DIM;
    return ch == CHANNEL_1 ? UI_OSC_COLOR_CH1_DIM : UI_OSC_COLOR_CH2_DIM;
}
