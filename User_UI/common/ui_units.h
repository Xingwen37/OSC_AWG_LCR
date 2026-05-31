#ifndef UI_UNITS_H
#define UI_UNITS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ui_conf.h"
#include "ui_osc_meta.h"
#include "ui_awg_meta.h"
#include "ui_dwm_meta.h"
// 单位描述符
typedef struct {
    const char *unit_symbol; // 单位符号 (V, Hz, Ω, F)
    ui_unit_prefix_t base_idx;  // 默认数据的起始量级
} ui_unit_def_t;

void ui_anim_drawer_y(void * var, int32_t v);
void ui_label_set_float_fmt(lv_obj_t * label, const char * prefix, float val,const char * unit_prefix_str, const char * suffix);
void ui_label_set_float_extended(lv_obj_t * label, const char * prefix, float val, int decimals, const char * suffix);
void ui_label_set_val_auto(lv_obj_t *label, ui_meas_type_t type,const char * prefix, float value, int sig_figs);

#ifdef __cplusplus
}
#endif

#endif
