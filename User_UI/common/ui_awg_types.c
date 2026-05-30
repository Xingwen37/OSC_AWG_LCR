#include "ui_awg_types.h"

wave_type_t AWG_WAVE_TYPE[] = {
    {SINE_WAVE, "Sine"},
    {SQUARE_WAVE, "Square"},
    {TRIANGLE_WAVE, "Triangle"},
    {PULSE_WAVE, "Pulse"},
    {NOISE_WAVE, "Noise"}
};

signal_data_meta_t AWG_SIGNAL_DATA_META[] = {
    {MEASURE_TYPE_FREQ, "Freq"},
    {MEASURE_TYPE_VOLTAGE, "Vpp"},
    {MEASURE_TYPE_VOLTAGE, "Offset"}
};
