#include "ui_awg_meta.h"

/* commit 12 起：本文件只保留两张 AWG META 表。所有 getter/setter shim 已删除。 */

awg_wave_meta_t AWG_WAVE_META[] = {
    {AWG_WAVE_SINE,     "Sine"},
    {AWG_WAVE_SQUARE,   "Square"},
    {AWG_WAVE_TRIANGLE, "Triangle"},
    {AWG_WAVE_PULSE,    "Pulse"},
    {AWG_WAVE_NOISE,    "Noise"},
};

awg_param_meta_t AWG_PARAM_META[] = {
    {UI_MEAS_TYPE_FREQ, "Freq"},
    {UI_MEAS_TYPE_VOLT, "Vpp"},
    {UI_MEAS_TYPE_VOLT, "Offset"},
};
