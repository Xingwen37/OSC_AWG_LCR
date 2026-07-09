#include "views/view_measure_result_strip.h"

#include <stdio.h>

#define RESULT_STRIP_X 0
#define RESULT_STRIP_Y 372
#define RESULT_STRIP_W 590
#define RESULT_STRIP_H 48
#define RESULT_CARD_W 82
#define RESULT_CARD_H 38
#define RESULT_CARD_STEP 88

typedef struct {
    char name[UI_MEASURE_RESULT_STRIP_MAX_TEXT];
    char value[UI_MEASURE_RESULT_STRIP_MAX_TEXT];
    uint32_t color;
    bool visible;
} measure_result_item_store_t;

typedef struct {
    bool enabled;
    uint16_t count;
    measure_result_item_store_t items[UI_MEASURE_RESULT_STRIP_MAX_ITEMS];
} measure_result_source_store_t;

static lv_obj_t *s_root;
static lv_obj_t *s_content;
static lv_obj_t *s_cards[UI_MEASURE_RESULT_STRIP_MAX_ITEMS];
static lv_obj_t *s_name_labels[UI_MEASURE_RESULT_STRIP_MAX_ITEMS];
static lv_obj_t *s_value_labels[UI_MEASURE_RESULT_STRIP_MAX_ITEMS];
static ui_measure_source_t s_card_sources[UI_MEASURE_RESULT_STRIP_MAX_ITEMS];
static uint16_t s_card_source_indices[UI_MEASURE_RESULT_STRIP_MAX_ITEMS];
static ui_measure_result_click_cb_t s_click_cb;
static void *s_click_user_data;
static measure_result_source_store_t s_sources[UI_MEASURE_SOURCE_COUNT] = {
    [UI_MEASURE_SOURCE_OSC] = {.enabled = true},
};

static void hide_all_cards(void)
{
    for (uint16_t i = 0; i < UI_MEASURE_RESULT_STRIP_MAX_ITEMS; i++) {
        if (s_cards[i]) lv_obj_add_flag(s_cards[i], LV_OBJ_FLAG_HIDDEN);
    }
}

static bool source_has_visible_items(ui_measure_source_t source)
{
    if (source >= UI_MEASURE_SOURCE_COUNT) return false;
    if (!s_sources[source].enabled) return false;
    for (uint16_t i = 0; i < s_sources[source].count; i++) {
        if (s_sources[source].items[i].visible) return true;
    }
    return false;
}

static void refresh_strip(void)
{
    if (!s_root) return;

    uint16_t slot = 0;
    int32_t x = 4;
    for (int source = 0; source < UI_MEASURE_SOURCE_COUNT; source++) {
        if (!s_sources[source].enabled) continue;
        for (uint16_t i = 0; i < s_sources[source].count && slot < UI_MEASURE_RESULT_STRIP_MAX_ITEMS; i++) {
            measure_result_item_store_t *item = &s_sources[source].items[i];
            if (!item->visible) continue;

            lv_obj_t *card = s_cards[slot];
            if (!card) continue;

            lv_obj_set_pos(card, x, 2);
            lv_obj_set_style_border_color(card, lv_color_hex(item->color), 0);
            lv_obj_set_style_text_color(s_name_labels[slot], lv_color_hex(item->color), 0);
            lv_label_set_text(s_name_labels[slot], item->name);
            lv_label_set_text(s_value_labels[slot], item->value);
            s_card_sources[slot] = (ui_measure_source_t)source;
            s_card_source_indices[slot] = i;
            lv_obj_clear_flag(card, LV_OBJ_FLAG_HIDDEN);

            slot++;
            x += RESULT_CARD_STEP;
        }
    }

    for (uint16_t i = slot; i < UI_MEASURE_RESULT_STRIP_MAX_ITEMS; i++) {
        if (s_cards[i]) lv_obj_add_flag(s_cards[i], LV_OBJ_FLAG_HIDDEN);
    }

    int32_t content_w = slot > 0 ? (8 + (int32_t)slot * RESULT_CARD_STEP) : RESULT_STRIP_W;
    if (content_w < RESULT_STRIP_W) content_w = RESULT_STRIP_W;
    lv_obj_set_size(s_content, content_w, RESULT_STRIP_H - 2);

    if (slot > 0) {
        lv_obj_clear_flag(s_root, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(s_root);
    } else {
        lv_obj_add_flag(s_root, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_update_layout(s_root);
}

static void card_click_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED || !s_click_cb) return;

    lv_obj_t *card = lv_event_get_current_target(event);
    for (uint16_t i = 0; i < UI_MEASURE_RESULT_STRIP_MAX_ITEMS; i++) {
        if (s_cards[i] == card && !lv_obj_has_flag(card, LV_OBJ_FLAG_HIDDEN)) {
            s_click_cb(s_card_sources[i], s_card_source_indices[i], s_click_user_data);
            return;
        }
    }
}

void view_measure_result_strip_init(lv_obj_t *screen)
{
    if (!screen || s_root) return;

    s_root = lv_obj_create(screen);
    lv_obj_set_pos(s_root, RESULT_STRIP_X, RESULT_STRIP_Y);
    lv_obj_set_size(s_root, RESULT_STRIP_W, RESULT_STRIP_H);
    lv_obj_set_style_bg_color(s_root, lv_color_hex(0x111B20), 0);
    lv_obj_set_style_bg_opa(s_root, 235, 0);
    lv_obj_set_style_border_width(s_root, 1, 0);
    lv_obj_set_style_border_color(s_root, lv_color_hex(0x2A3A40), 0);
    lv_obj_set_style_radius(s_root, 0, 0);
    lv_obj_set_style_pad_all(s_root, 0, 0);
    lv_obj_set_style_pad_gap(s_root, 0, 0);
    lv_obj_set_scroll_dir(s_root, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(s_root, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_flag(s_root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_root, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(s_root, LV_OBJ_FLAG_HIDDEN);

    s_content = lv_obj_create(s_root);
    lv_obj_remove_style_all(s_content);
    lv_obj_set_pos(s_content, 0, 0);
    lv_obj_set_size(s_content, RESULT_STRIP_W, RESULT_STRIP_H - 2);
    lv_obj_remove_flag(s_content, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    for (uint16_t i = 0; i < UI_MEASURE_RESULT_STRIP_MAX_ITEMS; i++) {
        lv_obj_t *card = lv_obj_create(s_content);
        lv_obj_set_pos(card, 4 + (int32_t)i * RESULT_CARD_STEP, 2);
        lv_obj_set_size(card, RESULT_CARD_W, RESULT_CARD_H);
        lv_obj_set_style_bg_color(card, lv_color_hex(0x1C2A2F), 0);
        lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(card, 1, 0);
        lv_obj_set_style_border_color(card, lv_color_hex(0x58666D), 0);
        lv_obj_set_style_radius(card, 6, 0);
        lv_obj_set_style_pad_all(card, 2, 0);
        lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(card, LV_OBJ_FLAG_EVENT_BUBBLE);
        lv_obj_add_flag(card, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_event_cb(card, card_click_event_cb, LV_EVENT_CLICKED, NULL);

        lv_obj_t *name = lv_label_create(card);
        lv_obj_set_pos(name, 3, 3);
        lv_obj_set_width(name, RESULT_CARD_W - 6);
        lv_obj_set_style_text_font(name, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(name, lv_color_hex(0xF0F6F8), 0);
        lv_label_set_long_mode(name, LV_LABEL_LONG_CLIP);
        lv_obj_add_flag(name, LV_OBJ_FLAG_EVENT_BUBBLE);

        lv_obj_t *value = lv_label_create(card);
        lv_obj_set_pos(value, 3, 19);
        lv_obj_set_width(value, RESULT_CARD_W - 6);
        lv_obj_set_style_text_font(value, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(value, lv_color_hex(0xF0F6F8), 0);
        lv_label_set_long_mode(value, LV_LABEL_LONG_CLIP);
        lv_obj_add_flag(value, LV_OBJ_FLAG_EVENT_BUBBLE);

        s_cards[i] = card;
        s_name_labels[i] = name;
        s_value_labels[i] = value;
    }

    hide_all_cards();
    refresh_strip();
}

void view_measure_result_strip_set_source_items(ui_measure_source_t source,
                                                const ui_measure_result_item_t *items,
                                                uint16_t count)
{
    if (source >= UI_MEASURE_SOURCE_COUNT) return;
    if (count > UI_MEASURE_RESULT_STRIP_MAX_ITEMS) count = UI_MEASURE_RESULT_STRIP_MAX_ITEMS;

    s_sources[source].count = count;
    for (uint16_t i = 0; i < count; i++) {
        snprintf(s_sources[source].items[i].name,
                 sizeof(s_sources[source].items[i].name),
                 "%s",
                 items && items[i].name ? items[i].name : "");
        snprintf(s_sources[source].items[i].value,
                 sizeof(s_sources[source].items[i].value),
                 "%s",
                 items && items[i].value ? items[i].value : "");
        s_sources[source].items[i].color = items ? items[i].color : 0xFFFFFF;
        s_sources[source].items[i].visible = items ? items[i].visible : false;
    }
    refresh_strip();
}

void view_measure_result_strip_set_source_enabled(ui_measure_source_t source, bool enabled)
{
    if (source >= UI_MEASURE_SOURCE_COUNT) return;
    s_sources[source].enabled = enabled;
    refresh_strip();
}

void view_measure_result_strip_set_click_cb(ui_measure_result_click_cb_t cb,
                                            void *user_data)
{
    s_click_cb = cb;
    s_click_user_data = user_data;
}

bool view_measure_result_strip_has_any_visible_items(void)
{
    for (int i = 0; i < UI_MEASURE_SOURCE_COUNT; i++) {
        if (source_has_visible_items((ui_measure_source_t)i)) return true;
    }
    return false;
}

bool view_measure_result_strip_has_visible_items(const ui_measure_result_item_t *items, uint16_t count)
{
    if (!items) return false;
    for (uint16_t i = 0; i < count; i++) {
        if (items[i].visible) return true;
    }
    return false;
}
