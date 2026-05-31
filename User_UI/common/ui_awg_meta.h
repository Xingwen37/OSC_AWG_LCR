#ifndef UI_AWG_META_H
#define UI_AWG_META_H

/* commit 12 起：本头文件只保留 AWG 相关的枚举和 META 表。
 * 所有 getter/setter 已迁到 data/awg_data.{c,h}。 */

#include "ui_conf.h"

typedef enum {
    AWG_PARAM_FREQ = 0,
    AWG_PARAM_VPP,
    AWG_PARAM_OFFSET,
    AWG_PARAM_COUNT
} awg_param_t;

typedef enum {
    AWG_WAVE_NONE = 0xFF,
    AWG_WAVE_SINE = 0,
    AWG_WAVE_SQUARE,
    AWG_WAVE_TRIANGLE,
    AWG_WAVE_PULSE,
    AWG_WAVE_NOISE,
    AWG_WAVE_COUNT
} awg_wave_type_t;

typedef struct {
    awg_wave_type_t wave_type;
    const char *name;
} awg_wave_meta_t;

typedef struct {
    ui_meas_type_t measure_type;
    const char *name;
} awg_param_meta_t;

extern awg_param_meta_t AWG_PARAM_META[];
extern awg_wave_meta_t AWG_WAVE_META[];

#endif /* UI_AWG_META_H */
