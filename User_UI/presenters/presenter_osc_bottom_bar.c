#include "presenter_osc_bottom_bar.h"
#include "data/osc_data.h"
#include "models/model_awg_toolbar.h"
#include "models/model_osc_toolbar.h"
#include "presenters/presenter_awg_config_modal.h"
#include "presenters/presenter_osc_channel_dialog.h"
#include "views/view_awg_toolbar.h"
#include "views/view_lcr_panel.h"
#include "views/view_lcr_toolbar.h"
#include "views/view_osc_toolbar.h"
#include "views/view_osc_wave_display.h"

static void bottom_channel_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    ui_channel_t ch = (ui_channel_t)(uintptr_t)lv_event_get_user_data(e);
    if (ch >= UI_CH_COUNT) return;

    presenter_awg_config_modal_close();
    osc_data_set_selected_channel(ch);
    model_awg_toolbar_set_visible(false);
    model_osc_toolbar_set_visible(true);
    view_awg_toolbar_set_visible(false);
    view_lcr_panel_set_visible(false);
    view_lcr_toolbar_set_visible(false);
    view_osc_toolbar_set_visible(true);
    view_osc_toolbar_update();
    view_osc_wave_display_sync_layout();
    view_osc_bottom_bar_update();
    presenter_osc_channel_dialog_open(ch);
}

void presenter_osc_bottom_bar_update(void)
{
    model_osc_bottom_bar_update();
    view_osc_bottom_bar_update();
}

void event_init_osc_bottom_bar(void)
{
    lv_obj_add_event_cb(view_osc_bottom_bar[UI_CH_1], bottom_channel_event_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)UI_CH_1);
    lv_obj_add_event_cb(view_osc_bottom_bar[UI_CH_2], bottom_channel_event_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)UI_CH_2);
}
