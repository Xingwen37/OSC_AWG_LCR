#include "ui_conf.h"

typedef enum
{
    multimeter_nonse = 0xFF,
    Voltage = 0,
    Resistor,
    Capacitor,
    Power,
    multimeter_count
} multimeter_type_t;

typedef struct
{
    measure_type_t measure_type;
    const char *name;
}multimeter_data_meta_t;


typedef struct
{
    float data[multimeter_count];
    multimeter_type_t multimeter_type;
    bool is_enabled;
} bottom_multimeter_bar_t;


typedef struct {
    bottom_multimeter_bar_t bottom_multimeter_bar;
} multimeter_widgets_global_t;

extern multimeter_data_meta_t MULTIMETER_META[];
// 万用表数据访问接口声明

/**
 * @brief 获取万用表全局数据指针
 * @return 万用表全局数据指针
 */
multimeter_widgets_global_t* dwm_get_global_data(void);

/**
 * @brief 获取万用表特定类型的数据
 * @param type 万用表类型
 * @return 对应类型的数据值
 */
float dwm_get_data(multimeter_type_t type);

/**
 * @brief 设置万用表特定类型的数据
 * @param type 万用表类型
 * @param value 要设置的数据值
 */
void dwm_set_data(multimeter_type_t type, float value);

/**
 * @brief 获取万用表类型
 * @return 万用表类型
 */
multimeter_type_t dwm_get_type(void);

/**
 * @brief 设置万用表类型
 * @param type 要设置的万用表类型
 */
void dwm_set_type(multimeter_type_t type);

/**
 * @brief 获取万用表使能状态
 * @return 使能状态（true为使能，false为禁用）
 */
bool dwm_get_enabled(void);

/**
 * @brief 设置万用表使能状态
 * @param enabled 使能状态（true为使能，false为禁用）
 */
void dwm_set_enabled(bool enabled);
