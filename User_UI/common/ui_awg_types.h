#ifndef UI_AWG_TYPES_H
#define UI_AWG_TYPES_H

#include "ui_conf.h"

typedef enum
{
    Frequency = 0,
    Peak_to_peak,
    Offset,
    signal_data_count
} signal_data_index_t;

typedef enum
{
    WAVE_NONE = 0xFF,
    SINE_WAVE = 0,
    SQUARE_WAVE,
    TRIANGLE_WAVE,
    PULSE_WAVE,
    NOISE_WAVE,
    WAVE_COUNT
} signal_wave_type_t;

typedef struct
{
    signal_wave_type_t wave_type;
    const char *name;
} wave_type_t;

typedef struct
{
    measure_type_t measure_type;
    const char *name;
} signal_data_meta_t;

extern signal_data_meta_t AWG_SIGNAL_DATA_META[];
extern wave_type_t AWG_WAVE_TYPE[];

#endif /* UI_AWG_TYPES_H */
