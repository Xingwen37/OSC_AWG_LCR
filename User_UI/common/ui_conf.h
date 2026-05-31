#ifndef UI_CONF_H
#define UI_CONF_H

#include "lvgl.h"

//#include <windows.h>

//#define HAL_Delay(ms) Sleep(ms)

LV_FONT_DECLARE(font_montserrat_14);

#define UI_COLOR_BG_MAIN            0x0A0A10
/* RGB565 encoding of UI_COLOR_BG_MAIN (0x0A0A10), provided for BSP layers
 * that take RGB565 directly (rgblcd_clear / rgblcd_fill).
 * R=0x0A → 1 in 5-bit, G=0x0A → 2 in 6-bit, B=0x10 → 2 in 5-bit
 * → (1<<11) | (2<<5) | 2 = 0x0842 (dark grey-blue). */
#define UI_COLOR_BG_MAIN_RGB565     0x0842
#define UI_COLOR_BG_PANEL           0x1F1F2E

#define UI_OSC_COLOR_CH1            0x00F0FF
#define UI_OSC_COLOR_CH1_DIM        0x008080

#define UI_OSC_COLOR_CH2            0xFFFF00
#define UI_OSC_COLOR_CH2_DIM        0x806B00

#define UI_AWG_COLOR_CH1            0xF000FF
#define UI_AWG_COLOR_CH1_DIM        0x800080

#define UI_AWG_COLOR_CH2            0x3366FF
#define UI_AWG_COLOR_CH2_DIM        0x002280

#define UI_DWM_COLOR_CH1            0x00E060
#define UI_DWM_COLOR_CH1_DIM        0x005020

#define UI_COLOR_BTN_DIM            0x2F2F3E

// 快捷功能按键配色
#define UI_BTN_COLOR_WHITE          0xFFFFFF  // 常态白
#define UI_BTN_COLOR_WHITE_DIM      0x606060  // 按下变暗
#define UI_BTN_COLOR_RUN            0x00FF33  // 运行绿
#define UI_BTN_COLOR_STOP           0xFF2020  // 停止红
#define UI_BTN_COLOR_WAIT           0xFF9900  // 等待触发橙

typedef enum {
    CHANNEL_NONE = 0xFF,
    CHANNEL_1 = 0,
    CHANNEL_2 = 1,
    CHANNEL_COUNT = 2
} channel_index_t;

// 定义输入数据默认代表的量级 (相对于标准SI单位)
#define UNIT_BASE_VOLT  UNIT_PREFIX_NONE // 电压默认 V
#define UNIT_BASE_FREQ  UNIT_PREFIX_NONE // 频率默认 Hz
#define UNIT_BASE_RES   UNIT_PREFIX_NONE // 电阻默认 Ω
#define UNIT_BASE_CAP   UNIT_PREFIX_NANO // 电容默认 nF
#define UNIT_BASE_POWER UNIT_PREFIX_NONE // 功率默认 W
#define UNIT_BASE_TIME  UNIT_PREFIX_MILLI // 时间默认 s
#define UNIT_BASE_PERCENTAGE UNIT_PREFIX_NONE // 百分比默认 %

// 单位前缀索引
typedef enum {
    UNIT_PREFIX_PICO = 0, // p
    UNIT_PREFIX_NANO,     // n
    UNIT_PREFIX_MICRO,    // u
    UNIT_PREFIX_MILLI,    // m
    UNIT_PREFIX_NONE,     // (Base unit, e.g., V, Hz)
    UNIT_PREFIX_KILO,     // k
    UNIT_PREFIX_MEGA,     // M
    UNIT_PREFIX_GIGA,     // G
    UNIT_PREFIX_MAX
} unit_prefix_t;
// 支持的物理量类型
typedef enum {
    MEASURE_TYPE_VOLTAGE,
    MEASURE_TYPE_FREQ,
    MEASURE_TYPE_RESISTANCE,
    MEASURE_TYPE_CAPACITANCE,
    MEASURE_TYPE_POWER,
    MEASURE_TYPE_TIME,
    MEASURE_TYPE_PERCENTAGE
} measure_type_t;

#endif
