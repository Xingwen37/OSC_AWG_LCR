#ifndef UI_HELPERS_H
#define UI_HELPERS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ui_conf.h"
#include "ui_osc_helper.h"
#include "ui_awg_helper.h"
#include "ui_dwm_helper.h"
// 单位描述符
typedef struct {
    const char *unit_symbol; // 单位符号 (V, Hz, Ω, F)
    unit_prefix_t base_idx;  // 默认数据的起始量级
} unit_def_t;

void anim_drawer_y(void * var, int32_t v);
void ui_set_label_float_fmt(lv_obj_t * label, const char * prefix, float val,const char * unit_prefix_str, const char * suffix);
void ui_set_label_float_extended(lv_obj_t * label, const char * prefix, float val, int decimals, const char * suffix);
void lv_label_set_val_auto(lv_obj_t *label, measure_type_t type,const char * prefix, float value, int sig_figs);

#ifdef __cplusplus
}
#endif

#endif
