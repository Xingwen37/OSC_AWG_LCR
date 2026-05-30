#include "model_osc_meas_setting_modal.h"
#include "common/ui_osc_helper.h"

void model_osc_meas_setting_modal_init(void)
{
    osc_set_meas_types(CHANNEL_2, MEAS_NONE);
    osc_set_meas_types(CHANNEL_1, MEAS_NONE);
}
