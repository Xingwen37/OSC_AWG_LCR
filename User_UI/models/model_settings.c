#include "model_bottom_oscilloscope_bar.h"
#include "model_bottom_signal_generator_bar.h"
#include "model_settings.h"
#include "model_bottom_multimeter_bar.h"
#include "model_sidebar_navigation.h"
#include "model_oscilloscope_toolbar.h"
#include "model_oscilloscope_waveform.h"

/**
 * @brief 初始化所有模块的数据模型
 * @details 调用各个子模块的初始化函数，设置初始状态和默认值
 */
void model_all_modules_init(void)
{
    model_bottom_oscilloscope_bar_init();
    model_bottom_signal_generator_bar_init();
    model_bottom_multimeter_bar_init();
    model_sidebar_navigation_init();
    model_oscilloscope_toolbar_init();
    model_oscilloscope_waveform_init();
}


/**
 * @brief 更新所有模块的数据模型
 * @details 调用各个子模块的更新函数，刷新数据显示
 */
void model_all_modules_update(void)
{
    model_update_bottom_oscilloscope_bar();
    model_update_bottom_signal_generator_bar();
    model_update_bottom_multimeter_bar();
    model_update_oscilloscope_cursor_toolbar();
}
