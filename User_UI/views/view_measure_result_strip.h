#ifndef VIEW_MEASURE_RESULT_STRIP_H
#define VIEW_MEASURE_RESULT_STRIP_H

#include "lvgl/lvgl.h"
#include <stdbool.h>
#include <stdint.h>

#define UI_MEASURE_RESULT_STRIP_MAX_ITEMS 24
#define UI_MEASURE_RESULT_STRIP_MAX_TEXT  32

typedef struct {
    const char *name;
    const char *value;
    uint32_t color;
    bool visible;
} ui_measure_result_item_t;

typedef enum {
    UI_MEASURE_SOURCE_OSC = 0,
    UI_MEASURE_SOURCE_LCR,
    UI_MEASURE_SOURCE_COUNT
} ui_measure_source_t;

typedef void (*ui_measure_result_click_cb_t)(ui_measure_source_t source,
                                             uint16_t source_index,
                                             void *user_data);

void view_measure_result_strip_init(lv_obj_t *screen);
void view_measure_result_strip_set_source_items(ui_measure_source_t source,
                                                const ui_measure_result_item_t *items,
                                                uint16_t count);
void view_measure_result_strip_set_source_enabled(ui_measure_source_t source, bool enabled);
void view_measure_result_strip_set_click_cb(ui_measure_result_click_cb_t cb,
                                            void *user_data);
bool view_measure_result_strip_has_any_visible_items(void);
bool view_measure_result_strip_has_visible_items(const ui_measure_result_item_t *items, uint16_t count);

#endif /* VIEW_MEASURE_RESULT_STRIP_H */
