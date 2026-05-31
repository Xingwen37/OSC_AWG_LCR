#include "data/awg_data.h"
#include "data/ui_sync.h"

static awg_state_t s_state;
static bool        s_inited = false;

void awg_data_init_once(void)
{
    if (s_inited) return;
    s_inited = true;

    /* 默认：CH1 选中，两通道都启用，正弦波 */
    for (int ch = 0; ch < 2; ch++) {
        s_state.wave_type[ch]  = AWG_WAVE_SINE;
        s_state.ch_enabled[ch] = true;
        for (int i = 0; i < AWG_PARAM_COUNT; i++) s_state.data[ch][i] = 0.0f;
    }
    s_state.selected_channel = UI_CH_1;
    s_state.version = 1;
}

void awg_data_snapshot(awg_state_t *out)
{
    UI_LOCK();
    *out = s_state;
    UI_UNLOCK();
}

uint32_t awg_data_get_version(void)
{
    return UI_ATOMIC_LOAD(&s_state.version);
}

/* ---------- getter ---------- */
ui_channel_t awg_data_get_selected_channel(void)
{
    ui_channel_t v; UI_LOCK(); v = s_state.selected_channel; UI_UNLOCK(); return v;
}

float awg_data_get_data(ui_channel_t ch, awg_param_t idx)
{
    if (ch >= 2 || idx >= AWG_PARAM_COUNT) return 0.0f;
    float v; UI_LOCK(); v = s_state.data[ch][idx]; UI_UNLOCK(); return v;
}

awg_wave_type_t awg_data_get_wave_type(ui_channel_t ch)
{
    if (ch >= 2) return AWG_WAVE_NONE;
    awg_wave_type_t v; UI_LOCK(); v = s_state.wave_type[ch]; UI_UNLOCK(); return v;
}

bool awg_data_get_ch_enabled(ui_channel_t ch)
{
    if (ch >= 2) return false;
    bool v; UI_LOCK(); v = s_state.ch_enabled[ch]; UI_UNLOCK(); return v;
}

/* ---------- setter ----------
 * 全部加 "值未变直接 return" 短路:无脑 bump version 会让监听这个 group 的
 * view update_cb 每 100 ms 跑一次 set_text/style 路径,UI 线程被持续重画.
 * 与 osc_data setter (osc_data.c::141) 风格一致. */
void awg_data_set_data(ui_channel_t ch, awg_param_t idx, float value)
{
    if (ch >= 2 || idx >= AWG_PARAM_COUNT) return;
    UI_LOCK();
    if (s_state.data[ch][idx] == value) { UI_UNLOCK(); return; }
    s_state.data[ch][idx] = value;
    s_state.version++;
    UI_UNLOCK();
}

void awg_data_set_wave_type(ui_channel_t ch, awg_wave_type_t wave_type)
{
    if (ch >= 2) return;
    UI_LOCK();
    if (s_state.wave_type[ch] == wave_type) { UI_UNLOCK(); return; }
    s_state.wave_type[ch] = wave_type;
    s_state.version++;
    UI_UNLOCK();
}

void awg_data_set_ch_enabled(ui_channel_t ch, bool enabled)
{
    if (ch >= 2) return;
    UI_LOCK();
    if (s_state.ch_enabled[ch] == enabled) { UI_UNLOCK(); return; }
    s_state.ch_enabled[ch] = enabled;
    s_state.version++;
    UI_UNLOCK();
}

void awg_data_set_selected_channel(ui_channel_t ch)
{
    UI_LOCK();
    if (s_state.selected_channel == ch) { UI_UNLOCK(); return; }
    s_state.selected_channel = ch;
    s_state.version++;
    UI_UNLOCK();
}
