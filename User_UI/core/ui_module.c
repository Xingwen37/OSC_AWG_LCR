#include "core/ui_module.h"
#include "lvgl/lvgl.h"

/* 模块注册表上限。每个模块在 main() 前的构造函数里注册一次。
 * 超过上限的注册会被丢弃并触发断言（开发期可见）。 */
#define UI_MODULE_MAX 64

static const ui_module_t *s_modules[UI_MODULE_MAX];
static uint32_t s_module_count = 0;

void ui_module_register(const ui_module_t *module)
{
    if (module == NULL) return;
    if (s_module_count >= UI_MODULE_MAX) {
        LV_ASSERT_MSG(0, "ui_module: registry full, raise UI_MODULE_MAX");
        return;
    }
    s_modules[s_module_count++] = module;
}

uint32_t ui_module_count(void)
{
    return s_module_count;
}

const ui_module_t *ui_module_get(uint32_t index)
{
    if (index >= s_module_count) return NULL;
    return s_modules[index];
}
