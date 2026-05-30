#include "core/ui_kernel.h"
#include "core/ui_module.h"
#include "common/ui_conf.h"
#include "lvgl/lvgl.h"

/* Sentinel 描述符：保证 ui_modules 段至少有一个成员，
 * 这样 MinGW PE/COFF 才会生成 __start_/__stop_ 边界符号。
 * 遍历时按 name==NULL 跳过。 */
UI_MODULE_REGISTER(ui_kernel_sentinel) = { .name = NULL };

extern const ui_module_t __start_ui_modules[];
extern const ui_module_t __stop_ui_modules[];

#define MODULES_BEGIN  __start_ui_modules
#define MODULES_END    __stop_ui_modules
#define MODULE_COUNT   ((size_t)(MODULES_END - MODULES_BEGIN))
#define MAX_MODULES    64

static uint32_t s_last_run_ms[MAX_MODULES];

void ui_kernel_init(void)
{
    LV_ASSERT_MSG(MODULE_COUNT <= MAX_MODULES,
                  "ui_kernel: too many modules, raise MAX_MODULES");

    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_screen_load(screen);

    for (const ui_module_t *m = MODULES_BEGIN; m < MODULES_END; m++) {
        if (m->name && m->init) m->init(screen);
    }
    for (const ui_module_t *m = MODULES_BEGIN; m < MODULES_END; m++) {
        if (m->name && m->event_init) m->event_init();
    }
}

void ui_kernel_tick(void)
{
    uint32_t now = lv_tick_get();
    size_t idx = 0;
    for (const ui_module_t *m = MODULES_BEGIN; m < MODULES_END; m++, idx++) {
        if (!m->name || !m->update) continue;
        if (m->update_period_ms == 0 ||
            (uint32_t)(now - s_last_run_ms[idx]) >= m->update_period_ms) {
            m->update();
            s_last_run_ms[idx] = now;
        }
    }
}
