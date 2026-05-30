#ifndef PRESENTER_GLOBAL_H
#define PRESENTER_GLOBAL_H

#include "presenter_bottom_oscilloscope_bar.h"
#include "presenter_osc_meas_setting_modal.h"
#include "presenter_bottom_signal_generator_bar.h"
#include "presenter_signal_generator_setting_modal.h"
#include "presenter_sidebar_navigation.h"
#include "presenter_oscilloscope_toolbar.h"
#include "presenter_oscilloscope_cursors_toolbar.h"
#include "presenter_oscilloscope_waveform.h"

void presenter_all_modules_init();
void presenter_all_modules_update();
void presenter_all_modules_event_init();

#endif
