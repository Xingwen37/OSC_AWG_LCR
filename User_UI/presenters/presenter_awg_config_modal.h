#ifndef PRESENTER_AWG_CONFIG_MODAL_H
#define PRESENTER_AWG_CONFIG_MODAL_H

#include "common/ui_conf.h"
#include <stdbool.h>

void presenter_awg_config_modal_open(ui_channel_t channel);
void presenter_awg_config_modal_close(void);
bool presenter_awg_config_modal_is_visible(void);
void event_init_awg_config_modal(void);

#endif /* PRESENTER_AWG_CONFIG_MODAL_H */
