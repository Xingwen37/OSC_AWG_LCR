#ifndef DWM_DATA_H
#define DWM_DATA_H

#include <stdint.h>
#include <stdbool.h>
#include "common/ui_dwm_types.h"

typedef struct {
    float             data[multimeter_count];
    multimeter_type_t type;
    bool              is_enabled;
    uint32_t          version;
} dwm_state_t;

void     dwm_data_init_once(void);
void     dwm_data_snapshot(dwm_state_t *out);
uint32_t dwm_data_get_version(void);

void dwm_data_set_value(multimeter_type_t type, float value);
void dwm_data_set_type(multimeter_type_t type);
void dwm_data_set_enabled(bool enabled);

#endif /* DWM_DATA_H */
