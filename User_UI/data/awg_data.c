#include "data/awg_data.h"
#include "data/ui_sync.h"

static awg_state_t s_state;
static bool        s_inited;

void awg_data_init_once(void)
{
    if (s_inited) return;
    s_inited = true;

    for (int ch = 0; ch < CHANNEL_COUNT; ch++) {
        s_state.wave_type[ch]  = SINE_WAVE;
        s_state.ch_enabled[ch] = true;
    }
    s_state.selected_channel = CHANNEL_NONE;
    s_state.version          = 1;
}

void awg_data_snapshot(awg_state_t *out)
{
    UI_LOCK();
    *out = s_state;
    UI_UNLOCK();
}

uint32_t awg_data_get_version(void)
{
    return UI_ATOMIC_LOAD_U32(&s_state.version);
}

void awg_data_set_value(channel_index_t ch, signal_data_index_t idx, float v)
{
    if (ch >= CHANNEL_COUNT || idx >= signal_data_count) return;
    UI_LOCK();
    s_state.data[ch][idx] = v;
    s_state.version++;
    UI_UNLOCK();
}

void awg_data_set_wave_type(channel_index_t ch, signal_wave_type_t wave_type)
{
    if (ch >= CHANNEL_COUNT) return;
    UI_LOCK();
    s_state.wave_type[ch] = wave_type;
    s_state.version++;
    UI_UNLOCK();
}

void awg_data_set_ch_enabled(channel_index_t ch, bool enabled)
{
    if (ch >= CHANNEL_COUNT) return;
    UI_LOCK();
    s_state.ch_enabled[ch] = enabled;
    s_state.version++;
    UI_UNLOCK();
}

void awg_data_set_selected_channel(channel_index_t ch)
{
    UI_LOCK();
    s_state.selected_channel = ch;
    s_state.version++;
    UI_UNLOCK();
}
