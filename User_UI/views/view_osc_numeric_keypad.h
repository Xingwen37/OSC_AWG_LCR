#ifndef VIEW_OSC_NUMERIC_KEYPAD_H
#define VIEW_OSC_NUMERIC_KEYPAD_H

#include "lvgl/lvgl.h"

typedef enum {
    OSC_NUMERIC_KIND_VOLTAGE = 0,
    OSC_NUMERIC_KIND_TIME
} osc_numeric_kind_t;

typedef void (*osc_numeric_apply_cb_t)(float value);

void osc_numeric_keypad_open(const char *title,
                             osc_numeric_kind_t kind,
                             float current_value,
                             osc_numeric_apply_cb_t apply_cb);

#endif /* VIEW_OSC_NUMERIC_KEYPAD_H */
