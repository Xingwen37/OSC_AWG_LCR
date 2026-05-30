#include "presenter_global.h"
#include "views/view_settings.h"
#include "models/model_settings.h"



/**
 * @brief 初始化所有模块的Presenter层
 * @details 调用模型层和视图层的初始化函数，建立数据与界面的连接
 */
void presenter_all_modules_init()
{
    //model_all_modules_init();
    view_all_modules_init();
}

/**
 * @brief 更新所有模块的Presenter层
 * @details 调用模型层的更新函数获取最新数据，然后调用视图层的更新函数刷新界面
 */
void presenter_all_modules_update()
{
    model_all_modules_update();
    view_all_modules_update();
}

/**
 * @brief 初始化所有模块的事件处理
 * @details 调用各个子模块的事件初始化函数，设置用户交互处理逻辑
 */
void presenter_all_modules_event_init()
{
    event_init_bottom_oscilloscope_bar();
    event_init_osc_meas_setting_modal();
    event_init_bottom_signal_generator_bar();
    event_init_signal_generator_setting_modal();
    event_init_sidebar_navigation();
    event_init_oscilloscope_navigation();
    event_init_oscilloscope_cursors_toolbar_setting_buttom();
    event_init_oscilloscope_waveform();
}
