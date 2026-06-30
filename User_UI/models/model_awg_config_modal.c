#include "model_awg_config_modal.h"

static bool s_visible;
static float s_phase[UI_CH_COUNT];

void model_awg_config_modal_init(void)
{
    s_visible = false;
    for (int i = 0; i < UI_CH_COUNT; i++) s_phase[i] = 0.0f;
}

void model_awg_config_modal_set_visible(bool visible)
{
    s_visible = visible;
}

bool model_awg_config_modal_get_visible(void)
{
    return s_visible;
}

void model_awg_config_modal_set_phase(ui_channel_t channel, float phase)
{
    if (channel >= UI_CH_COUNT) return;
    if (phase < -360.0f) phase = -360.0f;
    if (phase > 360.0f) phase = 360.0f;
    s_phase[channel] = phase;
}

float model_awg_config_modal_get_phase(ui_channel_t channel)
{
    return channel < UI_CH_COUNT ? s_phase[channel] : 0.0f;
}
