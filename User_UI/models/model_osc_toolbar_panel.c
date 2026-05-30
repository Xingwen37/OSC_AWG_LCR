#include "model_osc_toolbar_panel.h"
#include "../common/ui_units.h"
#include "data/osc_data.h"
#include "common/ui_geometry.h"

static osc_toolbar_option_t current_option = OSC_TOOLBAR_VERTICAL;
static bool is_visible = false;

void model_osc_toolbar_panel_init(void)
{
    current_option = OSC_TOOLBAR_CURSORS;
    is_visible = false;
}

osc_toolbar_option_t model_osc_toolbar_panel_get_selected(void)
{
    return current_option;
}

void model_osc_toolbar_panel_set_selected(osc_toolbar_option_t option)
{
    if (option >= 0 && option < OSC_TOOLBAR_COUNT) current_option = option;
}

bool model_osc_toolbar_panel_get_visible(void)
{
    return is_visible;
}

void model_osc_toolbar_panel_set_visible(bool visible)
{
    is_visible = visible;
}

/* 像素 → 物理量已在 cursor_line_move_event_cb 完成；这里只算 dX/dY/freq。 */
void model_update_osc_cursors_panel(void)
{
    osc_state_t s;
    osc_data_snapshot(&s);
    channel_index_t ch = s.selected_channel;
    if (ch >= CHANNEL_COUNT) return;
    if (!s.cursor_enabled[CursorA] && !s.cursor_enabled[CursorB]) return;

    float dX = s.cursor_value[ch][cursor_AX] - s.cursor_value[ch][cursor_BX];
    float dY = s.cursor_value[ch][cursor_AY] - s.cursor_value[ch][cursor_BY];
    osc_data_set_cursor_value(ch, cursor_dX, dX);
    osc_data_set_cursor_value(ch, cursor_dY, dY);
    osc_data_set_cursor_value(ch, cursor_f, ui_geom_dx_to_freq(dX));
}
