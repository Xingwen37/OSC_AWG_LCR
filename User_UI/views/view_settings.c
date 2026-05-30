#include "views/view_settings.h"
#include "view_bottom_oscilloscope_bar.h"
#include "view_osc_meas_setting_modal.h"
#include "view_bottom_signal_generator_bar.h"
#include "view_signal_setting_modal.h"
#include "view_bottom_multimeter_bar.h"
#include "view_sidebar_navigation.h"
#include "view_oscilloscope_toolbar.h"
#include "view_oscilloscope_navigation.h"
#include "view_oscilloscope_waveform.h"
#include "common/ui_helpers.h"

lv_obj_t * oscilloscope_screen;

void view_all_modules_init(void)
{
    oscilloscope_screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(oscilloscope_screen, lv_color_hex(UI_COLOR_BG_MAIN), 0 );

    view_oscilloscope_waveform_init(oscilloscope_screen);
    view_bottom_oscilloscope_bar_init(oscilloscope_screen);
    view_bottom_signal_generator_bar_init(oscilloscope_screen);
    view_osc_meas_setting_modal_init(oscilloscope_screen);
    view_signal_setting_modal_init(oscilloscope_screen);
    view_bottom_multimeter_bar_init(oscilloscope_screen);
    view_sidebar_navigation_init(oscilloscope_screen);
    view_oscilloscope_toolbar_init(oscilloscope_screen);
    view_oscilloscope_navigation_init(oscilloscope_screen);

    lv_obj_remove_flag(oscilloscope_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_screen_load(oscilloscope_screen);
}
void view_all_modules_update(void)
{
    view_update_bottom_oscilloscope_bar();
    view_update_bottom_signal_generator_bar();
    view_update_bottom_multimeter_bar();
    view_update_oscilloscope_toolbar();
    view_update_oscilloscope_waveform();
    view_update_oscilloscope_waveform();
}
