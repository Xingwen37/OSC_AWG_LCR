#ifndef UI_LCR_META_H
#define UI_LCR_META_H

#include "ui_conf.h"

typedef enum {
    LCR_PRIMARY_L = 0,
    LCR_PRIMARY_C,
    LCR_PRIMARY_R,
    LCR_PRIMARY_Z,
    LCR_PRIMARY_COUNT
} lcr_primary_t;

typedef enum {
    LCR_EQ_SERIES = 0,
    LCR_EQ_PARALLEL,
    LCR_EQ_COUNT
} lcr_equiv_t;

typedef enum {
    LCR_RANGE_AUTO = 0,
    LCR_RANGE_MANUAL,
    LCR_RANGE_COUNT
} lcr_range_mode_t;

typedef enum {
    LCR_COND_AUTO = 0,
    LCR_COND_MANUAL,
    LCR_COND_COUNT
} lcr_condition_mode_t;

typedef struct {
    ui_meas_type_t measure_type;
    const char *name;
    const char *symbol;
} lcr_primary_meta_t;

extern const lcr_primary_meta_t LCR_PRIMARY_META[LCR_PRIMARY_COUNT];
extern const char * const LCR_EQ_META[LCR_EQ_COUNT];
extern const char * const LCR_RANGE_META[LCR_RANGE_COUNT];
extern const char * const LCR_COND_META[LCR_COND_COUNT];

#endif /* UI_LCR_META_H */
