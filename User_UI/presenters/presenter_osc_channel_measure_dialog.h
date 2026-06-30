#ifndef PRESENTER_OSC_CHANNEL_MEASURE_DIALOG_H
#define PRESENTER_OSC_CHANNEL_MEASURE_DIALOG_H

#include "common/ui_conf.h"
#include <stdbool.h>

void presenter_osc_channel_measure_dialog_open(ui_channel_t channel);
void presenter_osc_channel_measure_dialog_close(void);
bool presenter_osc_channel_measure_dialog_is_visible(void);
void event_init_osc_channel_measure_dialog(void);

#endif /* PRESENTER_OSC_CHANNEL_MEASURE_DIALOG_H */
