#include "ui_dwm_meta.h"

/* commit 12 起：本文件只保留万用表 META 表。所有 getter/setter shim 已删除。 */

dwm_meas_meta_t DWM_MEAS_META[] = {
    {UI_MEAS_TYPE_VOLT,  "Voltage"},
    {UI_MEAS_TYPE_RES,   "Resistor"},
    {UI_MEAS_TYPE_CAP,   "Capacitor"},
    {UI_MEAS_TYPE_POWER, "Power"},
};
