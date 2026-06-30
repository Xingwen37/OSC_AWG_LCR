#include "ui_units.h"
#include <stdio.h>
#include <math.h>

// 前缀字符串表
static const char *PREFIX_STR[] = {"p", "n", "u", "m", "", "k", "M", "G"};
// 单位配置表 (根据类型获取符号和默认量级)
static const ui_unit_def_t UNIT_CONFIG[] = {
    [UI_MEAS_TYPE_VOLT]  = { "V",  UI_UNIT_BASE_VOLT },
    [UI_MEAS_TYPE_FREQ]  = { "Hz", UI_UNIT_BASE_FREQ },
    [UI_MEAS_TYPE_RES]   = { "Ohm", UI_UNIT_BASE_RES },
    [UI_MEAS_TYPE_CAP]   = { "F",  UI_UNIT_BASE_CAP },
    [UI_MEAS_TYPE_IND]   = { "H",  UI_UNIT_BASE_IND },
    [UI_MEAS_TYPE_POWER] = { "W",  UI_UNIT_BASE_POWER },
    [UI_MEAS_TYPE_TIME]  = { "s",  UI_UNIT_BASE_TIME },
    [UI_MEAS_TYPE_PCT]   = { "%",  UI_UNIT_BASE_PCT },
    [UI_MEAS_TYPE_ANGLE] = { "deg", UI_UNIT_BASE_ANGLE },
};

// 简单的整数 10 的幂函数，避免引入 math 库庞大的依赖
static int32_t ui_pow10(int n) {
    int32_t p = 1;
    while (n-- > 0) p *= 10;
    return p;
}
static void ui_set_label_val_int_impl(lv_obj_t * label, const char * prefix, int decimals, float value, const char * unit_prefix, const char * unit_symbol)
{
    // 1. 处理符号
    char sign_str[2] = "";
    if (value < 0) {
        value = -value;
        sign_str[0] = '-';
        sign_str[1] = '\0';
    }
    // 2. 计算放大倍数
    int32_t multiplier = ui_pow10(decimals);
    // 3. 提取整数部分
    int32_t int_part = (int32_t)value;
    // 4. 提取小数部分 (包含四舍五入逻辑)
    // 逻辑：(原值 - 整数部分) * 倍数 + 0.5 用于四舍五入
    int32_t frac_part = (int32_t)((value - int_part) * multiplier + 0.5f);
    // 5. 处理进位 (例如 1.99 保留1位小数 -> frac部分算出 10 -> 应进位成 2.0)
    if (frac_part >= multiplier) {
        int_part += 1;
        frac_part = 0;
    }
    // 6. 格式化输出
    // 格式说明：
    // %s: 前缀
    // %s: 符号
    // %d: 整数部分
    // .%0*d: 小数点及补零的小数部分 (*号允许传入动态宽度，即 decimals)
    // %s%s: 单位前缀及单位
    if (decimals > 0) {
        lv_label_set_text_fmt(label, "%s: %s%d.%0*d %s%s", 
                              prefix, 
                              sign_str, 
                              (int)int_part, 
                              decimals, (int)frac_part, 
                              unit_prefix, 
                              unit_symbol);
    } else {
        // 如果不需要小数，直接打印整数部分
        lv_label_set_text_fmt(label, "%s: %s%d %s%s", 
                              prefix, 
                              sign_str, 
                              (int)int_part, 
                              unit_prefix, 
                              unit_symbol);
    }
}
/**
 * @brief 自动设置带单位、自动量程、指定有效位数的文本
 * * @param label LVGL label 对象
 * @param type  测量类型 (电压、频率等)
 * @param value 输入的数值 (基于默认单位，如电压输入1.0代表1V，电容输入1.0代表1nF)
 * @param sig_figs 有效数字位数 (例如 4)
 */
void ui_label_set_val_auto(lv_obj_t *label, ui_meas_type_t type,const char * prefix, float value, int sig_figs)
{
    //获取当前类型的配置
    ui_unit_def_t config = UNIT_CONFIG[type];
    int current_idx = config.base_idx;
    float abs_val = fabsf(value);
    //处理 0 的特殊情况：保持基础量级，按 sig_figs 输出 "0.000 单位"
    if (abs_val == 0.0f) {
        int decimals = sig_figs - 1;
        if (decimals < 0) decimals = 0;
        ui_set_label_val_int_impl(label, prefix, decimals, 0.0f,
                                  PREFIX_STR[current_idx], config.unit_symbol);
        return;
    }
    // 向上切换 (例如 1200 mV -> 1.2 V)
    while (abs_val >= 1000.0f && current_idx < UI_UNIT_GIGA) {
        abs_val /= 1000.0f;
        value /= 1000.0f;
        current_idx++;
    }
    // 向下切换 (例如 0.005 V -> 5 mV)
    while (abs_val < 1.0f && abs_val > 0.0f && current_idx > UI_UNIT_PICO) {
        abs_val *= 1000.0f;
        value *= 1000.0f;
        current_idx--;
    }
    // 整数部分的位数
    int int_digits = (int)floorf(log10f(abs_val)) + 1; 
    if (int_digits < 1) int_digits = 1; // 理论上abs_val>=1，这里防守编程
    // 需要的小数位数 = 有效数字 - 整数位数
    int decimals = sig_figs - int_digits;
    if (decimals < 0) decimals = 0; // 如果整数位数超过有效数字，则不显示小数
    // 参数顺序：精度(int), 数值(float), 前缀(str), 单位(str)
    ui_set_label_val_int_impl(label, 
                          prefix, 
                          decimals, 
                          value, 
                          PREFIX_STR[current_idx], 
                          config.unit_symbol);
}

// 动画执行函数
void ui_anim_drawer_y(void * var, int32_t v)
{
    lv_obj_set_y((lv_obj_t *)var, v); // 修改 Y 坐标
}
