#include "ui_app.h"


void ui_app_init(void)
{

    presenter_all_modules_init();
    presenter_all_modules_event_init();
}

void ui_app_update(void)
{

    presenter_all_modules_update();

}
