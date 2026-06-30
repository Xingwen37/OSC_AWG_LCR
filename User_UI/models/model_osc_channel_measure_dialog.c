#include "model_osc_channel_measure_dialog.h"

static bool s_visible;
static osc_measure_tab_t s_tab;

void model_osc_channel_measure_dialog_init(void)
{
    s_visible = false;
    s_tab = OSC_MEASURE_TAB_VERTICAL;
}

void model_osc_channel_measure_dialog_set_visible(bool visible)
{
    s_visible = visible;
}

bool model_osc_channel_measure_dialog_get_visible(void)
{
    return s_visible;
}

void model_osc_channel_measure_dialog_set_tab(osc_measure_tab_t tab)
{
    if (tab >= OSC_MEASURE_TAB_COUNT) return;
    s_tab = tab;
}

osc_measure_tab_t model_osc_channel_measure_dialog_get_tab(void)
{
    return s_tab;
}
