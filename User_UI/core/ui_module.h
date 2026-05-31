#ifndef UI_MODULE_H
#define UI_MODULE_H

#include <stdint.h>
#include "lvgl/lvgl.h"

typedef struct {
    const char *name;
    void (*init)(lv_obj_t *screen);
    void (*update)(void);
    void (*event_init)(void);
    uint32_t update_period_ms;
} ui_module_t;

/* ---------- 模块注册表 ---------- */
/* 每个模块通过 UI_MODULE_REGISTER 在 main() 之前的构造函数里自动注册。
 * 内核（ui_kernel）通过 count/get 遍历，无需依赖链接器段符号。 */
void                ui_module_register(const ui_module_t *module);
uint32_t            ui_module_count(void);
const ui_module_t  *ui_module_get(uint32_t index);

#if defined(__GNUC__) || defined(__clang__)
    #define UI_MODULE_CONSTRUCTOR __attribute__((constructor, used))
#else
    #error "Unsupported compiler for UI_MODULE_REGISTER"
#endif

/* 用法：UI_MODULE_REGISTER(foo) = { .name="foo", .init=..., ... };
 * 展开为：描述符前置声明 + 自注册构造函数 + 描述符定义（供 = {...} 赋值）。 */
#define UI_MODULE_REGISTER(symbol)                                       \
    static const ui_module_t symbol##_descriptor;                        \
    UI_MODULE_CONSTRUCTOR static void symbol##_register(void) {           \
        ui_module_register(&symbol##_descriptor);                        \
    }                                                                     \
    static const ui_module_t symbol##_descriptor

#endif /* UI_MODULE_H */
