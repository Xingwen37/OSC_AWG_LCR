#ifndef MODEL_OSC_CHANNEL_DIALOG_H
#define MODEL_OSC_CHANNEL_DIALOG_H

#include "common/ui_conf.h"
#include <stdbool.h>

void model_osc_channel_dialog_init(void);
void model_osc_channel_dialog_set_visible(bool visible);
bool model_osc_channel_dialog_get_visible(void);
void model_osc_channel_dialog_toggle_probe_x10(ui_channel_t channel);
bool model_osc_channel_dialog_get_probe_x10(ui_channel_t channel);

#endif /* MODEL_OSC_CHANNEL_DIALOG_H */
