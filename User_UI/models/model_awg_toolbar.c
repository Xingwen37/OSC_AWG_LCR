#include "models/model_awg_toolbar.h"

static bool s_visible = false;

void model_awg_toolbar_init(void)
{
    s_visible = false;
}

bool model_awg_toolbar_get_visible(void)
{
    return s_visible;
}

void model_awg_toolbar_set_visible(bool visible)
{
    s_visible = visible;
}
