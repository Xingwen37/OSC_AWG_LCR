#ifndef UI_MODULE_H
#define UI_MODULE_H

#include <stdint.h>
#include "lvgl/lvgl.h"

typedef struct {
    const char *name;
    void      (*init)(lv_obj_t *screen);
    void      (*update)(void);
    void      (*event_init)(void);
    uint32_t   update_period_ms;
} ui_module_t;

#if defined(__GNUC__)
  #define UI_MODULE_SECTION \
      __attribute__((used, section("ui_modules"), aligned(__alignof__(ui_module_t))))
#elif defined(__ARMCC_VERSION)
  #define UI_MODULE_SECTION  __attribute__((used, section("ui_modules")))
#else
  #error "Unsupported compiler for UI_MODULE_REGISTER"
#endif

#define UI_MODULE_REGISTER(symbol) \
    static const ui_module_t symbol##_descriptor UI_MODULE_SECTION

#endif /* UI_MODULE_H */
