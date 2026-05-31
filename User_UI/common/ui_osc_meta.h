#ifndef UI_OSC_META_H
#define UI_OSC_META_H

/* commit 12 起：本头文件只保留 OSC 相关的展示常量、枚举、META 表和不属于
 * data 层的两个颜色查询函数。所有 getter/setter 已迁到 data/osc_data.{c,h}。
 * 老的 measure_widgets_global_t / bottom_measure_bar_t / cursor_t / waveform_t
 * 等聚合结构已删除，调用方使用 osc_state_t（osc_data 的快照类型）。 */

#include "ui_conf.h"

#define OSC_WAVE_AREA_W      590
#define OSC_WAVE_AREA_H      352
#define OSC_GRID_X_STEPS     10
#define OSC_GRID_Y_STEPS     8
#define OSC_TEST_DATA_LEN    8192
#define OSC_DISPLAY_DATA_LEN 1024

typedef enum {
    OSC_MEAS_NONE       = 0x0000,
    OSC_MEAS_FREQ       = (1 << 0),
    OSC_MEAS_V_MIN      = (1 << 1),
    OSC_MEAS_V_MAX      = (1 << 2),
    OSC_MEAS_V_AVG      = (1 << 3),
    OSC_MEAS_V_PP       = (1 << 4),
    OSC_MEAS_UP_TIME    = (1 << 5),
    OSC_MEAS_DOWN_TIME  = (1 << 6),
    OSC_MEAS_DUTY       = (1 << 7),
    OSC_MEAS_ALL        = 0xFFFF
} osc_meas_mask_t;

typedef struct {
    osc_meas_mask_t mask;
    ui_meas_type_t measure_type;
    const char *name;
} osc_meas_meta_t;

extern osc_meas_meta_t OSC_MEAS_META[];

enum {
    OSC_MEAS_BTN_FREQ,
    OSC_MEAS_BTN_V_MIN,
    OSC_MEAS_BTN_V_MAX,
    OSC_MEAS_BTN_V_AVG,
    OSC_MEAS_BTN_V_PP,
    OSC_MEAS_BTN_UP_TIME,
    OSC_MEAS_BTN_DOWN_TIME,
    OSC_MEAS_BTN_DUTY,
    OSC_MEAS_BTN_COUNT
};

typedef enum {
    OSC_CURSOR_DATA_AX,
    OSC_CURSOR_DATA_AY,
    OSC_CURSOR_DATA_BX,
    OSC_CURSOR_DATA_BY,
    OSC_CURSOR_DATA_DX,
    OSC_CURSOR_DATA_DY,
    OSC_CURSOR_DATA_F,
    OSC_CURSOR_DATA_COUNT
} osc_cursor_data_t;

typedef enum {
    OSC_CURSOR_A,
    OSC_CURSOR_B,
    OSC_CURSOR_COUNT
} osc_cursor_t;

typedef enum { OSC_AXIS_X, OSC_AXIS_Y, OSC_AXIS_COUNT } osc_axis_t;

typedef struct {
    ui_meas_type_t measure_type;
    const char *name;
} osc_cursor_meta_t;

extern osc_cursor_meta_t OSC_CURSOR_META[];

typedef enum {
    OSC_TRIG_MODE_AUTO,
    OSC_TRIG_MODE_NORMAL,
    OSC_TRIG_MODE_SINGLE
} osc_trig_mode_t;

typedef enum {
    OSC_TRIG_SLOPE_RISING,
    OSC_TRIG_SLOPE_FALLING,
    OSC_TRIG_SLOPE_ANY
} osc_trig_slope_t;

typedef enum {
    OSC_QUICK_AUTO,
    OSC_QUICK_SINGLE,
    OSC_QUICK_RUN_STOP,
    OSC_QUICK_CLEAR,
    OSC_QUICK_DEFAULT,
    OSC_QUICK_COUNT
} osc_quick_action_t;

#define OSC_MEAS_ENABLE(ch, mask)      ((ch)->meas_types |= (mask))
#define OSC_MEAS_DISABLE(ch, mask)     ((ch)->meas_types &= ~(mask))
#define OSC_MEAS_IS_DISABLED(ch, mask) (((ch)->meas_types & (mask)) == 0x0000)

/* 当前选中通道的展示色（不属于 data 层；纯派生自 osc_data_get_selected_channel） */
uint32_t osc_selected_channel_color_get(void);
uint32_t osc_selected_channel_color_dim_get(void);

#endif /* UI_OSC_META_H */
