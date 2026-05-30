#ifndef UI_DWM_TYPES_H
#define UI_DWM_TYPES_H

#include "ui_conf.h"

typedef enum
{
    MM_NONE = 0xFF,
    MM_VOLTAGE = 0,
    MM_RESISTANCE,
    MM_CAPACITANCE,
    MM_POWER,
    multimeter_count
} multimeter_type_t;

typedef struct
{
    measure_type_t measure_type;
    const char *name;
} multimeter_data_meta_t;

extern multimeter_data_meta_t DWM_MULTIMETER_META[];

#endif /* UI_DWM_TYPES_H */
