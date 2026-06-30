#ifndef PRESENTER_AWG_TOOLBAR_H
#define PRESENTER_AWG_TOOLBAR_H

#include "views/view_awg_toolbar.h"

typedef enum {
    AWG_NUMERIC_INPUT_NONE = 0,
    AWG_NUMERIC_INPUT_FREQUENCY,
    AWG_NUMERIC_INPUT_PERIOD,
    AWG_NUMERIC_INPUT_AMPLITUDE,
    AWG_NUMERIC_INPUT_OFFSET,
    AWG_NUMERIC_INPUT_HIGH,
    AWG_NUMERIC_INPUT_LOW,
    AWG_NUMERIC_INPUT_PHASE
} awg_numeric_input_target_t;

void event_init_awg_toolbar(void);
void presenter_awg_toolbar_begin_numeric_input(ui_channel_t channel,
                                               awg_numeric_input_target_t target);
void presenter_awg_toolbar_set_numeric_context(ui_channel_t channel,
                                               awg_numeric_input_target_t target);
void presenter_awg_toolbar_cancel_numeric_input(void);

#endif /* PRESENTER_AWG_TOOLBAR_H */
