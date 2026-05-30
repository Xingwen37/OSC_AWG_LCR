#include "models/model_bottom_multimeter_bar.h"
#include "common/ui_dwm_helper.h"

void model_bottom_multimeter_bar_init(void)
{
    dwm_set_enabled(true);
    dwm_set_data(Resistor, 150);
    dwm_set_type(Resistor);

}

static float temp_value = 0;
void model_update_bottom_multimeter_bar(void)
{
    dwm_set_data(Resistor, temp_value);
    temp_value = temp_value+1;
    if(temp_value == 66666666)
    {
        temp_value = 0;
    };
}
