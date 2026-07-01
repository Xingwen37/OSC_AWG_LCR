#include "presenter_osc_toolbar.h"

#include "../models/model_osc_toolbar.h"
#include "../models/model_awg_toolbar.h"
#include "../presenters/presenter_awg_config_modal.h"
#include "../presenters/presenter_osc_channel_dialog.h"
#include "../presenters/presenter_osc_channel_measure_dialog.h"
#include "../presenters/presenter_osc_numeric_input.h"
#include "../views/view_awg_toolbar.h"
#include "../views/view_lcr_panel.h"
#include "../views/view_lcr_toolbar.h"
#include "../views/view_osc_toolbar.h"
#include "../views/view_osc_wave_display.h"

void event_init_osc_navigation(void)
{
}

void handle_sidebar_module_change(ui_sidebar_module_t module)
{
    presenter_osc_numeric_input_force_cancel();
    bool show_osc = module == UI_SIDEBAR_OSC;
    bool show_lcr = module == UI_SIDEBAR_LCR;
    if (show_lcr) {
        presenter_awg_config_modal_close();
        presenter_osc_channel_dialog_close();
        presenter_osc_channel_measure_dialog_close();
    }
    model_awg_toolbar_set_visible(false);
    model_osc_toolbar_set_visible(show_osc);
    if (view_awg_toolbar && lv_obj_is_valid(view_awg_toolbar)) {
        view_awg_toolbar_set_visible(false);
    }
    view_osc_toolbar_set_visible(show_osc);
    view_lcr_panel_set_visible(show_lcr);
    view_lcr_toolbar_set_visible(show_lcr);
    view_osc_toolbar_update();
    if (show_osc) view_osc_wave_display_sync_layout();
    view_lcr_toolbar_update();
}
