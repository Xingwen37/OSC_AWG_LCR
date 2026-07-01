#include "core/ui_kernel.h"
#include "bridge/ui_backend_cmd.h"
#include "bridge/ui_backend_data.h"
#include "core/ui_module.h"
#include "common/ui_conf.h"
#include "lvgl/lvgl.h"

/* 每模块上次运行时刻（ms），下标与注册表索引一一对应 */
#define UI_KERNEL_MAX_MODULES 64
static uint32_t s_last_run_ms[UI_KERNEL_MAX_MODULES];

/* 在给定 screen 上跑两阶段 init（先建界面，再绑事件）。screen 的创建/加载由调用方负责。 */
static void ui_kernel_run_init(lv_obj_t *screen)
{
    uint32_t count = ui_module_count();
    LV_ASSERT_MSG(count <= UI_KERNEL_MAX_MODULES,
                  "ui_kernel: too many modules, raise UI_KERNEL_MAX_MODULES");

    /* 阶段一：所有模块构建界面 */
    for (uint32_t i = 0; i < count; i++) {
        const ui_module_t *m = ui_module_get(i);
        if (m && m->init) m->init(screen);
        s_last_run_ms[i] = 0;
    }

    /* 阶段二：所有模块绑定事件（界面已就绪，可安全跨模块引用控件） */
    for (uint32_t i = 0; i < count; i++) {
        const ui_module_t *m = ui_module_get(i);
        if (m && m->event_init) m->event_init();
    }
}

void ui_kernel_init(void)
{
    /* 自建主屏幕：UI_COLOR_BG_MAIN 背景，禁用滚动，加载为活动 screen。 */
    ui_backend_cmd_init();
    ui_backend_data_init_once();

    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_screen_load(screen);

    ui_kernel_run_init(screen);
}

void ui_kernel_tick(void)
{
    uint32_t now = lv_tick_get();
    uint32_t count = ui_module_count();

    for (uint32_t i = 0; i < count; i++) {
        const ui_module_t *m = ui_module_get(i);
        if (!m || !m->update) continue;

        uint32_t period = m->update_period_ms;
        if (period == 0 || (now - s_last_run_ms[i]) >= period) {
            m->update();
            s_last_run_ms[i] = now;
        }
    }
}
