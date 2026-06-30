#include "view_osc_cursor_toolbar.h"

#include "common/ui_conf.h"
#include "common/ui_osc_meta.h"
#include "common/ui_units.h"
#include "data/osc_data.h"

#define OSC_TOOLBAR_W 192
#define OSC_TOOLBAR_H 80
#define BTN_H 18
#define VALUE_ROW_H 14

lv_obj_t *osc_toolbar_cursors;
lv_obj_t *osc_cursor_btn_ch[UI_CH_COUNT];
lv_obj_t *osc_cursor_btn_axis[OSC_CURSOR_COUNT][OSC_AXIS_COUNT];
lv_obj_t *osc_cursor_trim_slider[OSC_CURSOR_COUNT];
lv_obj_t *cursor_data_label[OSC_CURSOR_DATA_COUNT];

static lv_obj_t *create_container(lv_obj_t *parent)
{
    lv_obj_t *container = lv_obj_create(parent);
    lv_obj_set_size(container, OSC_TOOLBAR_W, OSC_TOOLBAR_H);
    lv_obj_set_style_bg_color(container, lv_color_hex(0x1E1E29), 0);
    lv_obj_set_style_border_width(container, 1, 0);
    lv_obj_set_style_border_color(container, lv_color_hex(0x50505C), 0);
    lv_obj_set_style_pad_all(container, 2, 0);
    lv_obj_set_style_radius(container, 4, 0);
    lv_obj_remove_flag(container, LV_OBJ_FLAG_SCROLLABLE);
    return container;
}

static lv_obj_t *create_label(lv_obj_t *parent, const char *text, int32_t x, int32_t y)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(0xC6C7D2), 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
    lv_obj_set_pos(label, x, y);
    return label;
}

static lv_obj_t *create_button(lv_obj_t *parent, const char *text, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x2B2B36), 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(0x555563), 0);
    lv_obj_set_style_shadow_opa(btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(btn, 3, 0);
    lv_obj_set_style_pad_all(btn, 0, 0);
    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(label, w - 2);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(UI_BTN_COLOR_WHITE), 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
    lv_obj_center(label);
    return btn;
}

static lv_obj_t *create_trim_slider(lv_obj_t *parent)
{
    lv_obj_t *slider = lv_slider_create(parent);
    lv_obj_set_size(slider, 1, 1);
    lv_obj_add_flag(slider, LV_OBJ_FLAG_HIDDEN);
    lv_slider_set_range(slider, -20, 20);
    lv_slider_set_value(slider, 0, LV_ANIM_OFF);
    return slider;
}

lv_obj_t *view_create_osc_toolbar_cursors(lv_obj_t *parent)
{
    lv_obj_t *container = create_container(parent);

    create_label(container, "CURS", 6, 4);
    osc_cursor_btn_ch[UI_CH_1] = create_button(container, "1", 48, 2, 20, BTN_H);
    osc_cursor_btn_ch[UI_CH_2] = create_button(container, "2", 70, 2, 20, BTN_H);

    create_label(container, "A", 104, 4);
    osc_cursor_btn_axis[OSC_CURSOR_A][OSC_AXIS_X] = create_button(container, "X", 118, 2, 20, BTN_H);
    osc_cursor_btn_axis[OSC_CURSOR_A][OSC_AXIS_Y] = create_button(container, "Y", 140, 2, 20, BTN_H);
    create_label(container, "B", 104, 26);
    osc_cursor_btn_axis[OSC_CURSOR_B][OSC_AXIS_X] = create_button(container, "X", 118, 24, 20, BTN_H);
    osc_cursor_btn_axis[OSC_CURSOR_B][OSC_AXIS_Y] = create_button(container, "Y", 140, 24, 20, BTN_H);

    osc_cursor_trim_slider[OSC_CURSOR_A] = create_trim_slider(container);
    osc_cursor_trim_slider[OSC_CURSOR_B] = create_trim_slider(container);

    for (int i = 0; i < OSC_CURSOR_DATA_COUNT; i++) {
        cursor_data_label[i] = lv_label_create(container);
        lv_obj_set_size(cursor_data_label[i], 60, VALUE_ROW_H);
        lv_obj_set_style_text_font(cursor_data_label[i], &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(cursor_data_label[i], lv_color_hex(UI_BTN_COLOR_WHITE), 0);
        lv_label_set_long_mode(cursor_data_label[i], LV_LABEL_LONG_CLIP);
        lv_label_set_text_fmt(cursor_data_label[i], "%s: --", OSC_CURSOR_META[i].name);
        lv_obj_add_flag(cursor_data_label[i], LV_OBJ_FLAG_HIDDEN);
    }

    lv_obj_set_pos(cursor_data_label[OSC_CURSOR_DATA_DX], 6, 48);
    lv_obj_set_pos(cursor_data_label[OSC_CURSOR_DATA_DY], 70, 48);
    lv_obj_set_pos(cursor_data_label[OSC_CURSOR_DATA_F], 134, 48);
    lv_obj_set_width(cursor_data_label[OSC_CURSOR_DATA_F], 52);
    lv_obj_remove_flag(cursor_data_label[OSC_CURSOR_DATA_DX], LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(cursor_data_label[OSC_CURSOR_DATA_DY], LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(cursor_data_label[OSC_CURSOR_DATA_F], LV_OBJ_FLAG_HIDDEN);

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
        lv_obj_set_style_bg_color(osc_cursor_btn_ch[i], lv_color_hex(selected ? 0x424252 : 0x2B2B36), 0);
        lv_obj_set_style_border_color(osc_cursor_btn_ch[i], lv_color_hex(selected ? color : dim), 0);
        lv_obj_set_style_text_color(label, lv_color_hex(selected ? color : dim), 0);
    }

    uint32_t channel_color = ch == UI_CH_1 ? UI_OSC_COLOR_CH1 : UI_OSC_COLOR_CH2;
    for (int cursor = 0; cursor < OSC_CURSOR_COUNT; cursor++) {
        osc_axis_t selected_axis = s.cursor_axis[ch][cursor];
        if (selected_axis >= OSC_AXIS_COUNT) selected_axis = OSC_AXIS_X;

        for (int axis = 0; axis < OSC_AXIS_COUNT; axis++) {
            bool selected = axis == selected_axis;
            lv_obj_t *btn = osc_cursor_btn_axis[cursor][axis];
            lv_obj_t *label = lv_obj_get_child(btn, 0);
            lv_obj_set_style_bg_color(btn, lv_color_hex(selected ? 0x424252 : 0x2B2B36), 0);
            lv_obj_set_style_border_color(btn, lv_color_hex(selected ? channel_color : 0x555563), 0);
            lv_obj_set_style_text_color(label, lv_color_hex(selected ? channel_color : 0xA8A8B8), 0);
        }
    }

    for (int i = 0; i < OSC_CURSOR_DATA_COUNT; i++) {
        lv_obj_set_style_text_color(cursor_data_label[i], lv_color_hex(channel_color), 0);
        if (s.cursor_enabled[ch]) {
            ui_label_set_val_auto(cursor_data_label[i], OSC_CURSOR_META[i].measure_type,
                                  OSC_CURSOR_META[i].name, s.cursor_value[ch][i], 2);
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
