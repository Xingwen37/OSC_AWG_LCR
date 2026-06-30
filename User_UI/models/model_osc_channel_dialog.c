#include "model_osc_channel_dialog.h"

static bool s_visible;
static bool s_probe_x10[UI_CH_COUNT];

void model_osc_channel_dialog_init(void)
{
    s_visible = false;
    for (int i = 0; i < UI_CH_COUNT; i++) s_probe_x10[i] = false;
}

void model_osc_channel_dialog_set_visible(bool visible)
{
    s_visible = visible;
}

bool model_osc_channel_dialog_get_visible(void)
{
    return s_visible;
}

void model_osc_channel_dialog_toggle_probe_x10(ui_channel_t channel)
{
    if (channel >= UI_CH_COUNT) return;
    s_probe_x10[channel] = !s_probe_x10[channel];
}

bool model_osc_channel_dialog_get_probe_x10(ui_channel_t channel)
{
    if (channel >= UI_CH_COUNT) return false;
    return s_probe_x10[channel];
}
