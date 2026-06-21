#include "view_osc_cursor_toolbar.h"

#include "common/ui_conf.h"
#include "common/ui_osc_meta.h"
#include "common/ui_units.h"
#include "data/osc_data.h"

#define OSC_TOOLBAR_W 140
#define OSC_TOOLBAR_H 360
#define CHANNEL_BUTTON_H 36
#define AXIS_BUTTON_H 34

lv_obj_t *osc_toolbar_cursors;
lv_obj_t *osc_cursor_btn_ch[UI_CH_COUNT];
lv_obj_t *osc_cursor_btn_axis[OSC_CURSOR_COUNT][OSC_AXIS_COUNT];
lv_obj_t *osc_cursor_trim_slider[OSC_CURSOR_COUNT];
lv_obj_t *cursor_data_label[OSC_CURSOR_DATA_COUNT];

static lv_obj_t *create_container(lv_obj_t *parent)
{
    lv_obj_t *container = lv_obj_create(parent);
    lv_obj_set_size(container, OSC_TOOLBAR_W, OSC_TOOLBAR_H);
    lv_obj_set_style_bg_color(container, lv_color_hex(UI_COLOR_BG_PANEL), 0);
    lv_obj_set_style_border_width(container, 0, 0);
    lv_obj_set_style_pad_all(container, 6, 0);
    lv_obj_set_style_radius(container, 0, 0);
    lv_obj_align(container, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_remove_flag(container, LV_OBJ_FLAG_SCROLLABLE);
    return container;
}

static lv_obj_t *create_label(lv_obj_t *parent, const char *text, int32_t x, int32_t y)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(0xA8A8B8), 0);
    lv_obj_set_style_text_font(label, &font_montserrat_14, 0);
    lv_obj_set_pos(label, x, y);
    return label;
}

static lv_obj_t *create_button(lv_obj_t *parent, const char *text,
                               int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COLOR_BTN_DIM), 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_set_style_shadow_opa(btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(btn, 3, 0);
    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(UI_BTN_COLOR_WHITE), 0);
    lv_obj_set_style_text_font(label, &font_montserrat_14, 0);
    lv_obj_center(label);
    return btn;
}

static lv_obj_t *create_trim_slider(lv_obj_t *parent, int32_t y)
{
    lv_obj_t *center = lv_obj_create(parent);
    lv_obj_set_size(center, 2, 14);
    lv_obj_set_pos(center, 68, y + 3);
    lv_obj_set_style_bg_color(center, lv_color_hex(UI_BTN_COLOR_WHITE_DIM), 0);
    lv_obj_set_style_border_width(center, 0, 0);
    lv_obj_set_style_radius(center, 0, 0);
    lv_obj_set_style_pad_all(center, 0, 0);
    lv_obj_remove_flag(center, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *slider = lv_slider_create(parent);
    lv_obj_set_size(slider, 130, 6);
    lv_obj_set_pos(slider, 4, y + 7);
    lv_slider_set_range(slider, -20, 20);
    lv_slider_set_value(slider, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(slider, lv_color_hex(UI_COLOR_BTN_DIM), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(slider, 2, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(slider, LV_OPA_TRANSP, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_color_hex(UI_BTN_COLOR_WHITE), LV_PART_KNOB);
    lv_obj_set_style_width(slider, 10, LV_PART_KNOB);
    lv_obj_set_style_height(slider, 18, LV_PART_KNOB);
    lv_obj_set_style_radius(slider, 3, LV_PART_KNOB);
    lv_obj_set_style_border_width(slider, 1, LV_PART_KNOB);
    lv_obj_set_style_border_color(slider, lv_color_hex(UI_COLOR_BG_MAIN), LV_PART_KNOB);
    lv_obj_set_style_pad_all(slider, 0, LV_PART_KNOB);
    lv_obj_set_ext_click_area(slider, 13);

    return slider;
}

lv_obj_t *view_create_osc_toolbar_cursors(lv_obj_t *parent)
{
    lv_obj_t *container = create_container(parent);

    create_label(container, "CURSORS", 4, 2);

    osc_cursor_btn_ch[UI_CH_1] = create_button(container, "CH1", 4, 22, 64, CHANNEL_BUTTON_H);
    osc_cursor_btn_ch[UI_CH_2] = create_button(container, "CH2", 70, 22, 64, CHANNEL_BUTTON_H);

    create_label(container, "Cursor A", 4, 62);
    osc_cursor_btn_axis[OSC_CURSOR_A][OSC_AXIS_X] = create_button(container, "X", 4, 78, 64, AXIS_BUTTON_H);
    osc_cursor_btn_axis[OSC_CURSOR_A][OSC_AXIS_Y] = create_button(container, "Y", 70, 78, 64, AXIS_BUTTON_H);
    osc_cursor_trim_slider[OSC_CURSOR_A] = create_trim_slider(container, 116);

    create_label(container, "Cursor B", 4, 140);
    osc_cursor_btn_axis[OSC_CURSOR_B][OSC_AXIS_X] = create_button(container, "X", 4, 156, 64, AXIS_BUTTON_H);
    osc_cursor_btn_axis[OSC_CURSOR_B][OSC_AXIS_Y] = create_button(container, "Y", 70, 156, 64, AXIS_BUTTON_H);
    osc_cursor_trim_slider[OSC_CURSOR_B] = create_trim_slider(container, 194);

    create_label(container, "Values", 4, 218);
    for (int i = 0; i < OSC_CURSOR_DATA_COUNT; i++) {
        cursor_data_label[i] = lv_label_create(container);
        lv_obj_set_size(cursor_data_label[i], 130, 16);
        lv_obj_set_pos(cursor_data_label[i], 4, 236 + i * 16);
        lv_obj_set_style_text_font(cursor_data_label[i], &font_montserrat_14, 0);
        lv_obj_set_style_text_color(cursor_data_label[i], lv_color_hex(UI_BTN_COLOR_WHITE), 0);
        lv_label_set_text_fmt(cursor_data_label[i], "%s: --", OSC_CURSOR_META[i].name);
    }

    view_osc_cursor_toolbar_update();
    return container;
}

void view_osc_cursor_toolbar_update(void)
{
    osc_state_t s;
    osc_data_snapshot(&s);

    ui_channel_t ch = s.selected_channel;
    if (ch >= UI_CH_COUNT) ch = UI_CH_1;

    for (int i = 0; i < UI_CH_COUNT; i++) {
        uint32_t color = i == UI_CH_1 ? UI_OSC_COLOR_CH1 : UI_OSC_COLOR_CH2;
        uint32_t dim = i == UI_CH_1 ? UI_OSC_COLOR_CH1_DIM : UI_OSC_COLOR_CH2_DIM;
        bool selected = i == ch;
        lv_obj_t *label = lv_obj_get_child(osc_cursor_btn_ch[i], 0);
        lv_obj_set_style_bg_color(osc_cursor_btn_ch[i],
                                  lv_color_hex(selected ? 0x424252 : UI_COLOR_BTN_DIM), 0);
        lv_obj_set_style_border_color(osc_cursor_btn_ch[i],
                                      lv_color_hex(selected ? color : dim), 0);
        lv_obj_set_style_text_color(label, lv_color_hex(selected ? color : dim), 0);
    }

    uint32_t channel_color = ch == UI_CH_1 ? UI_OSC_COLOR_CH1 : UI_OSC_COLOR_CH2;
    for (int cursor = 0; cursor < OSC_CURSOR_COUNT; cursor++) {
        lv_obj_set_style_bg_color(osc_cursor_trim_slider[cursor],
                                  lv_color_hex(channel_color), LV_PART_KNOB);
    }

    for (int cursor = 0; cursor < OSC_CURSOR_COUNT; cursor++) {
        osc_axis_t selected_axis = s.cursor_axis[ch][cursor];
        if (selected_axis >= OSC_AXIS_COUNT) selected_axis = OSC_AXIS_X;

        for (int axis = 0; axis < OSC_AXIS_COUNT; axis++) {
            bool selected = axis == selected_axis;
            lv_obj_t *btn = osc_cursor_btn_axis[cursor][axis];
            lv_obj_t *label = lv_obj_get_child(btn, 0);
            lv_obj_set_style_bg_color(btn,
                                      lv_color_hex(selected ? 0x424252 : UI_COLOR_BTN_DIM), 0);
            lv_obj_set_style_border_color(btn,
                                          lv_color_hex(selected ? channel_color : UI_COLOR_BG_MAIN), 0);
            lv_obj_set_style_text_color(label,
                                        lv_color_hex(selected ? channel_color : 0xA8A8B8), 0);
        }
    }

    for (int i = 0; i < OSC_CURSOR_DATA_COUNT; i++) {
        lv_obj_set_style_text_color(cursor_data_label[i], lv_color_hex(channel_color), 0);
        if (s.cursor_enabled[ch]) {
            ui_label_set_val_auto(cursor_data_label[i],
                                  OSC_CURSOR_META[i].measure_type,
                                  OSC_CURSOR_META[i].name,
                                  s.cursor_value[ch][i],
                                  4);
        } else {
            lv_label_set_text_fmt(cursor_data_label[i], "%s: --", OSC_CURSOR_META[i].name);
        }
    }
}

void view_osc_cursor_toolbar_update_axis(osc_cursor_t cursor_index, osc_axis_t axis)
{
    (void)cursor_index;
    (void)axis;
    view_osc_cursor_toolbar_update();
}

void view_osc_cursor_toolbar_update_border_color(void)
{
    view_osc_cursor_toolbar_update();
}
