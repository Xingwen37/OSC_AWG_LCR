#include "data/dwm_data.h"
#include "data/ui_sync.h"

static dwm_state_t s_state;
static bool        s_inited = false;

void dwm_data_init_once(void)
{
    if (s_inited) return;
    s_inited = true;

    /* 套用原 model_dwm_bottom_bar_init() 的初值 */
    s_state.is_enabled    = true;
    s_state.type          = DWM_MEAS_RES;
    s_state.data[DWM_MEAS_RES] = 150.0f;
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
    return UI_ATOMIC_LOAD(&s_state.version);
}

/* setter 全部加 "值未变直接 return" 短路 —— 避免 stub 数据持续 bump version
 * 触发 view 不必要重画.与 osc_data / awg_data setter 风格一致. */
void dwm_data_set_value(dwm_meas_type_t type, float value)
{
    if (type >= DWM_MEAS_COUNT) return;
    UI_LOCK();
    if (s_state.data[type] == value) { UI_UNLOCK(); return; }
    s_state.data[type] = value;
    s_state.version++;
    UI_UNLOCK();
}

void dwm_data_set_type(dwm_meas_type_t type)
{
    if (type >= DWM_MEAS_COUNT) return;
    UI_LOCK();
    if (s_state.type == type) { UI_UNLOCK(); return; }
    s_state.type = type;
    s_state.version++;
    UI_UNLOCK();
}

void dwm_data_set_enabled(bool enabled)
{
    UI_LOCK();
    if (s_state.is_enabled == enabled) { UI_UNLOCK(); return; }
    s_state.is_enabled = enabled;
    s_state.version++;
    UI_UNLOCK();
}
