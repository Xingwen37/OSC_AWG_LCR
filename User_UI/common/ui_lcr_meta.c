#include "ui_lcr_meta.h"

const lcr_primary_meta_t LCR_PRIMARY_META[LCR_PRIMARY_COUNT] = {
    [LCR_PRIMARY_L] = {UI_MEAS_TYPE_IND, "Inductance", "L"},
    [LCR_PRIMARY_C] = {UI_MEAS_TYPE_CAP, "Capacitance", "C"},
    [LCR_PRIMARY_R] = {UI_MEAS_TYPE_RES, "Resistance", "R"},
    [LCR_PRIMARY_Z] = {UI_MEAS_TYPE_RES, "Impedance", "Z"},
};

const char * const LCR_EQ_META[LCR_EQ_COUNT] = {
    [LCR_EQ_SERIES] = "SER",
    [LCR_EQ_PARALLEL] = "PAR",
};

const char * const LCR_RANGE_META[LCR_RANGE_COUNT] = {
    [LCR_RANGE_AUTO] = "AUTO",
    [LCR_RANGE_MANUAL] = "MAN",
};

const char * const LCR_COND_META[LCR_COND_COUNT] = {
    [LCR_COND_AUTO] = "AUTO",
    [LCR_COND_MANUAL] = "MAN",
};
