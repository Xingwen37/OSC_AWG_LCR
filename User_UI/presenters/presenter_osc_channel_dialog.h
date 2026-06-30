#ifndef PRESENTER_OSC_CHANNEL_DIALOG_H
#define PRESENTER_OSC_CHANNEL_DIALOG_H

#include "common/ui_conf.h"
#include <stdbool.h>

void presenter_osc_channel_dialog_open(ui_channel_t channel);
void presenter_osc_channel_dialog_close(void);
void presenter_osc_channel_dialog_refresh(void);
bool presenter_osc_channel_dialog_is_visible(void);
void event_init_osc_channel_dialog(void);

#endif /* PRESENTER_OSC_CHANNEL_DIALOG_H */
