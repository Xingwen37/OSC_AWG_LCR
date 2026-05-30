#include "ui_dwm_helper.h"

// 静态全局变量，仅在当前文件可见
static multimeter_widgets_global_t multimeter_widgets_global;

 multimeter_data_meta_t MULTIMETER_META[] = {
    {MEASURE_TYPE_VOLTAGE, "Voltage"},
    {MEASURE_TYPE_RESISTANCE, "Resistor"}, // Ω 的 UTF-8 编码
    {MEASURE_TYPE_CAPACITANCE, "Capacitor"},
    {MEASURE_TYPE_POWER, "Power"}
};

// 万用表数据访问接口

/**
 * @brief 获取万用表全局数据指针
 * @return 万用表全局数据指针
 */
multimeter_widgets_global_t* dwm_get_global_data(void)
{
    return &multimeter_widgets_global;
}

/**
 * @brief 获取万用表特定类型的数据
 * @param type 万用表类型
 * @return 对应类型的数据值
 */
float dwm_get_data(multimeter_type_t type)
{
    if (type < multimeter_count) {
        return multimeter_widgets_global.bottom_multimeter_bar.data[type];
    }
    return 0.0f;
}

/**
 * @brief 设置万用表特定类型的数据
 * @param type 万用表类型
 * @param value 要设置的数据值
 */
void dwm_set_data(multimeter_type_t type, float value)
{
    if (type < multimeter_count) {
        multimeter_widgets_global.bottom_multimeter_bar.data[type] = value;
    }
}

/**
 * @brief 获取万用表类型
 * @return 万用表类型
 */
multimeter_type_t dwm_get_type(void)
{
    return multimeter_widgets_global.bottom_multimeter_bar.multimeter_type;
}

/**
 * @brief 设置万用表类型
 * @param type 要设置的万用表类型
 */
void dwm_set_type(multimeter_type_t type)
{
    multimeter_widgets_global.bottom_multimeter_bar.multimeter_type = type;
}

/**
 * @brief 获取万用表使能状态
 * @return 使能状态（true为使能，false为禁用）
 */
bool dwm_get_enabled(void)
{
    return multimeter_widgets_global.bottom_multimeter_bar.is_enabled;
}

/**
 * @brief 设置万用表使能状态
 * @param enabled 使能状态（true为使能，false为禁用）
 */
void dwm_set_enabled(bool enabled)
{
    multimeter_widgets_global.bottom_multimeter_bar.is_enabled = enabled;
}
