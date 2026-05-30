#ifndef AWG_DATA_H
#define AWG_DATA_H

#include <stdint.h>
#include <stdbool.h>
#include "common/ui_conf.h"
#include "common/ui_awg_types.h"

typedef struct {
    float              data[CHANNEL_COUNT][signal_data_count];
    signal_wave_type_t wave_type[CHANNEL_COUNT];
    bool               ch_enabled[CHANNEL_COUNT];
    channel_index_t    selected_channel;
    uint32_t           version;
} awg_state_t;

void     awg_data_init_once(void);
void     awg_data_snapshot(awg_state_t *out);
uint32_t awg_data_get_version(void);

void awg_data_set_value(channel_index_t ch, signal_data_index_t idx, float v);
void awg_data_set_wave_type(channel_index_t ch, signal_wave_type_t wave_type);
void awg_data_set_ch_enabled(channel_index_t ch, bool enabled);
void awg_data_set_selected_channel(channel_index_t ch);

#endif /* AWG_DATA_H */
