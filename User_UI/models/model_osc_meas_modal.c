#include "model_osc_meas_modal.h"
#include "data/osc_data.h"

void model_osc_meas_modal_init(void)
{
    osc_data_set_meas_types(UI_CH_2, OSC_MEAS_NONE);
    osc_data_set_meas_types(UI_CH_1, OSC_MEAS_NONE);
}
