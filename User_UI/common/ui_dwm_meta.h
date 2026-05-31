#ifndef UI_DWM_META_H
#define UI_DWM_META_H

/* commit 12 起：本头文件只保留万用表相关的枚举和 META 表。
 * 所有 getter/setter 已迁到 data/dwm_data.{c,h}（commit 7）。
 * 老 multimeter_widgets_global_t / bottom_multimeter_bar_t 已删除。 */

#include "ui_conf.h"

typedef enum {
    DWM_MEAS_NONE = 0xFF,
    DWM_MEAS_VOLT = 0,
    DWM_MEAS_RES,
    DWM_MEAS_CAP,
    DWM_MEAS_POWER,
    DWM_MEAS_COUNT
} dwm_meas_type_t;

typedef struct {
    ui_meas_type_t measure_type;
    const char *name;
} dwm_meas_meta_t;

extern dwm_meas_meta_t DWM_MEAS_META[];

#endif /* UI_DWM_META_H */
