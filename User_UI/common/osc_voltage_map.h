#ifndef OSC_VOLTAGE_MAP_H
#define OSC_VOLTAGE_MAP_H

#include "common/ui_conf.h"
#include <stdint.h>
#include <stdbool.h>

#define OSC_VOLTAGE_X1_FULL_SCALE_VOLTS  0.512f
#define OSC_VOLTAGE_X10_FULL_SCALE_VOLTS 5.12f

float osc_voltage_code_to_volts(ui_channel_t ch, int32_t code, bool probe_x10);
int32_t osc_voltage_volts_to_code(ui_channel_t ch, float voltage, bool probe_x10);

#endif /* OSC_VOLTAGE_MAP_H */
