#ifndef MODEL_OSC_CHANNEL_MEASURE_DIALOG_H
#define MODEL_OSC_CHANNEL_MEASURE_DIALOG_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    OSC_MEASURE_TAB_VERTICAL = 0,
    OSC_MEASURE_TAB_HORIZONTAL,
    OSC_MEASURE_TAB_OTHER,
    OSC_MEASURE_TAB_COUNT
} osc_measure_tab_t;

void model_osc_channel_measure_dialog_init(void);
void model_osc_channel_measure_dialog_set_visible(bool visible);
bool model_osc_channel_measure_dialog_get_visible(void);
void model_osc_channel_measure_dialog_set_tab(osc_measure_tab_t tab);
osc_measure_tab_t model_osc_channel_measure_dialog_get_tab(void);

#endif /* MODEL_OSC_CHANNEL_MEASURE_DIALOG_H */
