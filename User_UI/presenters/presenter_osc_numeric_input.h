#ifndef PRESENTER_OSC_NUMERIC_INPUT_H
#define PRESENTER_OSC_NUMERIC_INPUT_H

#include "common/ui_conf.h"
#include "lvgl/lvgl.h"

typedef enum {
    OSC_NUMERIC_INPUT_NONE = 0,
    OSC_NUMERIC_INPUT_VOLTAGE_OFFSET,
    OSC_NUMERIC_INPUT_TIME_OFFSET,
    OSC_NUMERIC_INPUT_TRIGGER_LEVEL,
    OSC_NUMERIC_INPUT_VOLTAGE_SCALE,
    OSC_NUMERIC_INPUT_TIME_SCALE
} osc_numeric_input_target_t;

void presenter_osc_numeric_input_begin(osc_numeric_input_target_t target,
                                       ui_channel_t channel);
void presenter_osc_numeric_input_cancel(void);
void presenter_osc_numeric_input_force_cancel(void);
void presenter_osc_numeric_input_update(void);
void event_init_osc_numeric_input(void);
bool presenter_osc_numeric_input_is_active(void);

#endif
