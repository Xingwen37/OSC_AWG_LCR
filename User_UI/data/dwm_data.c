#include "data/dwm_data.h"
#include "data/ui_sync.h"

static dwm_state_t s_state;
static bool        s_inited;

void dwm_data_init_once(void)
{
    if (s_inited) return;
    s_inited = true;

    s_state.is_enabled    = true;
    s_state.type          = MM_RESISTANCE;
    s_state.data[MM_RESISTANCE] = 150.0f;
    s_state.version       = 1;
}

void dwm_data_snapshot(dwm_state_t *out)
{
    UI_LOCK();
    *out = s_state;
    UI_UNLOCK();
}

uint32_t dwm_data_get_version(void)
{
    return UI_ATOMIC_LOAD_U32(&s_state.version);
}

void dwm_data_set_value(multimeter_type_t type, float value)
{
    if ((int)type < 0 || (int)type >= multimeter_count) return;
    UI_LOCK();
    s_state.data[type] = value;
    s_state.version++;
    UI_UNLOCK();
}

void dwm_data_set_type(multimeter_type_t type)
{
    if ((int)type < 0 || (int)type >= multimeter_count) return;
    UI_LOCK();
    s_state.type = type;
    s_state.version++;
    UI_UNLOCK();
}

void dwm_data_set_enabled(bool enabled)
{
    UI_LOCK();
    s_state.is_enabled = enabled;
    s_state.version++;
    UI_UNLOCK();
}
