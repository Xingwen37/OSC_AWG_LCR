#ifndef UI_OSC_TYPES_H
#define UI_OSC_TYPES_H

#include "ui_conf.h"

#define WAVEFORM_WIDTH  590
#define WAVEFORM_HEIGHT 352
#define GRID_X_STEPS    10
#define GRID_Y_STEPS    8
#define TEST_DATA_LENGTH 8192
#define DISPLAY_DATA_LENGTH 1024

typedef enum {
    MEAS_NONE       = 0x0000,      // 0000 0000
    MEAS_FREQ       = (1 << 0),    // 0000 0001
    MEAS_V_MIN      = (1 << 1),    // 0000 0010
    MEAS_V_MAX      = (1 << 2),    // 0000 0100
    MEAS_V_AVG      = (1 << 3),    // 0000 1000
    MEAS_V_PP       = (1 << 4),    // 0001 0000
    MEAS_UPTIME     = (1 << 5),    // 0010 0000
    MEAS_DOWNTIME   = (1 << 6),    // 0100 0000
    MEAS_DUTY       = (1 << 7),    // 1000 0000
    MEAS_ALL        = 0xFFFF       // (辅助掩码，用于全选或校验)
} osc_meas_mask_t;

typedef struct
{
    osc_meas_mask_t mask;
    measure_type_t measure_type;
    const char *name;
} meas_meta_t;

extern meas_meta_t OSC_MEAS_META[];

 enum
{
     OSC_IDX_FREQ,
     OSC_IDX_V_MIN,
     OSC_IDX_V_MAX,
     OSC_IDX_V_AVG,
     OSC_IDX_V_PP,
     OSC_IDX_UPTIME,
     OSC_IDX_DOWNTIME,
     OSC_IDX_DUTY,
     OSC_MEAS_IDX_COUNT
};

typedef enum
{
    cursor_AX,
    cursor_AY,
    cursor_BX,
    cursor_BY,
    cursor_dX,
    cursor_dY,
    cursor_f,
    cursor_data_count
} cursor_data_index_t;

typedef enum
{
    CursorA,
    CursorB,
    cursor_index_count
} cursor_index_t;

typedef enum
{
    X,
    Y
} axis_t;

typedef struct
{
    measure_type_t measure_type;
    const char *name;
} cursor_meta;

typedef enum {
    trigger_auto,
    trigger_normal,
    trigger_single
} trigger_mode_t;

typedef enum {
    Rising,
    Falling,
    Any
} trigger_slope_t;

enum Quick_actions
{
    AUTO,
    SINGLE,
    RUN_STOP,
    CLEAR,
    DEFAULT,
    quick_actions_count
};

extern cursor_meta OSC_CURSOR_META[];

#endif /* UI_OSC_TYPES_H */
