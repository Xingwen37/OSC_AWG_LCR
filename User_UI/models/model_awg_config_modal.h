#ifndef MODEL_AWG_CONFIG_MODAL_H
#define MODEL_AWG_CONFIG_MODAL_H

#include "common/ui_conf.h"
#include <stdbool.h>

void model_awg_config_modal_init(void);
void model_awg_config_modal_set_visible(bool visible);
bool model_awg_config_modal_get_visible(void);
void model_awg_config_modal_set_phase(ui_channel_t channel, float phase);
float model_awg_config_modal_get_phase(ui_channel_t channel);

#endif /* MODEL_AWG_CONFIG_MODAL_H */
