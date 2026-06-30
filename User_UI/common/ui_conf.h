#ifndef UI_CONF_H
#define UI_CONF_H

#include "lvgl/lvgl.h"

//#include <windows.h>

#define HAL_Delay(ms) Sleep(ms)

LV_FONT_DECLARE(font_montserrat_14);

#define UI_COLOR_BG_MAIN            0x0A0A10
#define UI_COLOR_BG_PANEL           0x1F1F2E

#define UI_OSC_COLOR_CH1            0x00F0FF
#define UI_OSC_COLOR_CH1_DIM        0x008080

#define UI_OSC_COLOR_CH2            0xFFFF00
#define UI_OSC_COLOR_CH2_DIM        0x806B00

#define UI_AWG_COLOR_CH1            0xF000FF
#define UI_AWG_COLOR_CH1_DIM        0x800080

#define UI_AWG_COLOR_CH2            0x3366FF
#define UI_AWG_COLOR_CH2_DIM        0x002280

#define UI_LCR_COLOR_CH1            0x00E060
#define UI_LCR_COLOR_CH1_DIM        0x005020

#define UI_COLOR_BTN_DIM            0x2F2F3E

// 快捷功能按键配色
#define UI_BTN_COLOR_WHITE          0xFFFFFF  // 常态白
#define UI_BTN_COLOR_WHITE_DIM      0x606060  // 按下变暗
#define UI_BTN_COLOR_RUN            0x00FF33  // 运行绿
#define UI_BTN_COLOR_STOP           0xFF2020  // 停止红
#define UI_BTN_COLOR_WAIT           0xFF9900  // 等待触发橙

typedef enum {
    UI_CH_NONE = 0xFF,
    UI_CH_1 = 0,
    UI_CH_2 = 1,
    UI_CH_COUNT = 2
} ui_channel_t;

// 定义输入数据默认代表的量级 (相对于标准SI单位)
#define UI_UNIT_BASE_VOLT  UI_UNIT_NONE // 电压默认 V
#define UI_UNIT_BASE_FREQ  UI_UNIT_NONE // 频率默认 Hz
#define UI_UNIT_BASE_RES   UI_UNIT_NONE // 电阻默认 Ω
#define UI_UNIT_BASE_CAP   UI_UNIT_NANO // 电容默认 nF
#define UI_UNIT_BASE_IND   UI_UNIT_MILLI // 电感默认 mH
#define UI_UNIT_BASE_POWER UI_UNIT_NONE // 功率默认 W
#define UI_UNIT_BASE_TIME  UI_UNIT_MILLI // 时间默认 s
#define UI_UNIT_BASE_PCT   UI_UNIT_NONE // 百分比默认 %
#define UI_UNIT_BASE_ANGLE UI_UNIT_NONE // 相角默认 deg

// 单位前缀索引
typedef enum {
    UI_UNIT_PICO = 0, // p
    UI_UNIT_NANO,     // n
    UI_UNIT_MICRO,    // u
    UI_UNIT_MILLI,    // m
    UI_UNIT_NONE,     // (Base unit, e.g., V, Hz)
    UI_UNIT_KILO,     // k
    UI_UNIT_MEGA,     // M
    UI_UNIT_GIGA,     // G
    UI_UNIT_COUNT
} ui_unit_prefix_t;
// 支持的物理量类型
typedef enum {
    UI_MEAS_TYPE_VOLT,
    UI_MEAS_TYPE_FREQ,
    UI_MEAS_TYPE_RES,
    UI_MEAS_TYPE_CAP,
    UI_MEAS_TYPE_IND,
    UI_MEAS_TYPE_POWER,
    UI_MEAS_TYPE_TIME,
    UI_MEAS_TYPE_PCT,
    UI_MEAS_TYPE_ANGLE
} ui_meas_type_t;

#endif
