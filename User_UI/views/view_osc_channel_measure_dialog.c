#include "view_osc_channel_measure_dialog.h"

#include "common/ui_osc_meta.h"
#include "core/ui_module.h"
#include "data/osc_data.h"
#include <stdio.h>

#define DIALOG_W 560
#define DIALOG_H 300

extern void event_init_osc_channel_measure_dialog(void);

lv_obj_t *osc_channel_measure_dialog_root;
lv_obj_t *osc_channel_measure_dialog_close_btn;
lv_obj_t *osc_channel_measure_dialog_clear_btn;
lv_obj_t *osc_channel_measure_dialog_tabs[OSC_MEASURE_TAB_COUNT];
lv_obj_t *osc_channel_measure_dialog_source_a_btns[UI_CH_COUNT];
lv_obj_t *osc_channel_measure_dialog_source_b_btns[UI_CH_COUNT];
lv_obj_t *osc_channel_measure_dialog_items[OSC_CHANNEL_MEASURE_ITEM_COUNT];

static lv_obj_t *s_dialog;
static lv_obj_t *s_preview_panel;
static lv_obj_t *s_source_b_label;
static lv_obj_t *s_item_labels[OSC_CHANNEL_MEASURE_ITEM_COUNT];

static const char *s_item_text[OSC_MEASURE_TAB_COUNT][OSC_CHANNEL_MEASURE_ITEM_COUNT] = {
    {
        "Max", "Min", "Vpp", "Top", "Base", "Amplitude",
        "High", "Mid", "Low", "Average", "RMS", "Cycle RMS",
        "AC RMS", "Overshoot", "Preshoot", "Area", "Cycle Area", ""
    },
    {
        "Period", "Freq", "Rise Time", "Fall Time", "+Width", "-Width",
        "+Duty", "-Duty", "+Pulses", "-Pulses", "Rise Edges", "Fall Edges",
        "Max Time", "Min Time", "+Slew", "-Slew", "", ""
    },
    {
        "Delay(r-r)", "Delay(r-f)", "Delay(f-r)", "Delay(f-f)", "Phase(r-r)", "Phase(r-f)",
        "Phase(f-r)", "Phase(f-f)", "", "", "", "",
        "", "", "", "", "", ""
    },
};

static const int16_t s_item_mask_index[OSC_MEASURE_TAB_COUNT][OSC_CHANNEL_MEASURE_ITEM_COUNT] = {
    {
        OSC_MEAS_BTN_V_MAX, OSC_MEAS_BTN_V_MIN, OSC_MEAS_BTN_V_PP, -1, -1, -1,
        -1, -1, -1, OSC_MEAS_BTN_V_AVG, -1, -1,
        -1, -1, -1, -1, -1, -1
    },
    {
        -1, OSC_MEAS_BTN_FREQ, OSC_MEAS_BTN_UP_TIME, OSC_MEAS_BTN_DOWN_TIME, -1, -1,
        OSC_MEAS_BTN_DUTY, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1
    },
    {
        -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1
    },
};

static uint32_t channel_color(ui_channel_t ch)
{
    return ch == UI_CH_2 ? UI_OSC_COLOR_CH2 : UI_OSC_COLOR_CH1;
}

static lv_obj_t *create_label(lv_obj_t *parent, const char *text,
                              int32_t x, int32_t y, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(label, &font_montserrat_14, 0);
    return label;
}

static lv_obj_t *create_button(lv_obj_t *parent, const char *text,
                               int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_pos(button, x, y);
    lv_obj_set_size(button, w, h);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x2A343A), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(button, 1, 0);
    lv_obj_set_style_border_color(button, lv_color_hex(0x58666D), 0);
    lv_obj_set_style_radius(button, 4, 0);
    lv_obj_set_style_shadow_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(button, 0, 0);
    lv_obj_remove_flag(button, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(0xD8E0E4), 0);
    lv_obj_set_style_text_font(label, &font_montserrat_14, 0);
    lv_obj_center(label);
    return button;
}

static void create_wire(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *wire = lv_obj_create(parent);
    lv_obj_set_pos(wire, x, y);
    lv_obj_set_size(wire, w, h);
    lv_obj_set_style_bg_color(wire, lv_color_hex(0xD8E0E4), 0);
    lv_obj_set_style_border_width(wire, 0, 0);
    lv_obj_set_style_radius(wire, 0, 0);
    lv_obj_set_style_pad_all(wire, 0, 0);
    lv_obj_remove_flag(wire, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
}

static void create_preview(void)
{
    s_preview_panel = lv_obj_create(s_dialog);
    lv_obj_set_pos(s_preview_panel, 12, 68);
    lv_obj_set_size(s_preview_panel, DIALOG_W - 24, 88);
    lv_obj_set_style_bg_color(s_preview_panel, lv_color_hex(0x2A363B), 0);
    lv_obj_set_style_border_width(s_preview_panel, 0, 0);
    lv_obj_set_style_radius(s_preview_panel, 0, 0);
    lv_obj_set_style_pad_all(s_preview_panel, 0, 0);
    lv_obj_remove_flag(s_preview_panel, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    create_wire(s_preview_panel, 62, 56, 46, 3);
    create_wire(s_preview_panel, 108, 28, 3, 31);
    create_wire(s_preview_panel, 108, 28, 64, 3);
    create_wire(s_preview_panel, 172, 28, 3, 31);
    create_wire(s_preview_panel, 172, 56, 44, 3);
    create_wire(s_preview_panel, 80, 18, 165, 3);

    create_label(s_preview_panel, "Source A", 342, 8, 0xD8E0E4);
    osc_channel_measure_dialog_source_a_btns[UI_CH_1] = create_button(s_preview_panel, "CH1", 342, 30, 54, 22);
    osc_channel_measure_dialog_source_a_btns[UI_CH_2] = create_button(s_preview_panel, "CH2", 342, 58, 54, 22);

    s_source_b_label = create_label(s_preview_panel, "Source B", 430, 8, 0xD8E0E4);
    osc_channel_measure_dialog_source_b_btns[UI_CH_1] = create_button(s_preview_panel, "CH1", 430, 30, 54, 22);
    osc_channel_measure_dialog_source_b_btns[UI_CH_2] = create_button(s_preview_panel, "CH2", 430, 58, 54, 22);
}

static void create_measure_items(void)
{
    for (int i = 0; i < OSC_CHANNEL_MEASURE_ITEM_COUNT; i++) {
        int col = i % 6;
        int row = i / 6;
        lv_obj_t *button = create_button(s_dialog, "", 14 + col * 89, 166 + row * 42, 76, 36);
        lv_obj_set_style_bg_opa(button, LV_OPA_30, 0);
        lv_obj_set_style_border_color(button, lv_color_hex(0x3B4A50), 0);
        osc_channel_measure_dialog_items[i] = button;

        lv_obj_t *icon = lv_obj_create(button);
        lv_obj_set_size(icon, 18, 18);
        lv_obj_set_pos(icon, 29, 2);
        lv_obj_set_style_bg_color(icon, lv_color_hex(0x3A4B50), 0);
        lv_obj_set_style_bg_opa(icon, LV_OPA_70, 0);
        lv_obj_set_style_border_width(icon, 1, 0);
        lv_obj_set_style_border_color(icon, lv_color_hex(0x819197), 0);
        lv_obj_set_style_radius(icon, 2, 0);
        lv_obj_remove_flag(icon, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t *label = lv_label_create(button);
        lv_obj_set_pos(label, 0, 22);
        lv_obj_set_width(label, 76);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_color(label, lv_color_hex(0xD8E0E4), 0);
        lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
        s_item_labels[i] = label;
    }
}

static void style_tab(lv_obj_t *tab, bool selected)
{
    lv_obj_t *label = lv_obj_get_child(tab, 0);
    lv_obj_set_style_bg_color(tab, lv_color_hex(selected ? 0x25383D : 0x202B30), 0);
    lv_obj_set_style_border_color(tab, lv_color_hex(selected ? 0x22C883 : 0x202B30), 0);
    lv_obj_set_style_text_color(label, lv_color_hex(selected ? 0xE8F0F2 : 0xAAB5BA), 0);
}

static void style_source_button(lv_obj_t *button, bool selected, uint32_t color)
{
    lv_obj_set_style_border_color(button, lv_color_hex(selected ? color : 0x58666D), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(button, 0),
                                lv_color_hex(selected ? color : 0xD8E0E4), 0);
}

void view_osc_channel_measure_dialog_init(lv_obj_t *screen)
{
    osc_channel_measure_dialog_root = lv_obj_create(screen);
    lv_obj_set_pos(osc_channel_measure_dialog_root, 0, 0);
    lv_obj_set_size(osc_channel_measure_dialog_root, OSC_WAVE_AREA_W, OSC_WAVE_AREA_H);
    lv_obj_set_style_bg_color(osc_channel_measure_dialog_root, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(osc_channel_measure_dialog_root, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(osc_channel_measure_dialog_root, 0, 0);
    lv_obj_set_style_radius(osc_channel_measure_dialog_root, 0, 0);
    lv_obj_set_style_pad_all(osc_channel_measure_dialog_root, 0, 0);
    lv_obj_add_flag(osc_channel_measure_dialog_root, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(osc_channel_measure_dialog_root, LV_OBJ_FLAG_SCROLLABLE);

    s_dialog = lv_obj_create(osc_channel_measure_dialog_root);
    lv_obj_set_size(s_dialog, DIALOG_W, DIALOG_H);
    lv_obj_align(s_dialog, LV_ALIGN_TOP_MID, 0, 26);
    lv_obj_set_style_bg_color(s_dialog, lv_color_hex(0x1B292E), 0);
    lv_obj_set_style_bg_opa(s_dialog, 235, 0);
    lv_obj_set_style_border_width(s_dialog, 1, 0);
    lv_obj_set_style_border_color(s_dialog, lv_color_hex(0x53636A), 0);
    lv_obj_set_style_radius(s_dialog, 7, 0);
    lv_obj_set_style_pad_all(s_dialog, 0, 0);
    lv_obj_remove_flag(s_dialog, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *header = lv_obj_create(s_dialog);
    lv_obj_set_pos(header, 0, 0);
    lv_obj_set_size(header, DIALOG_W, 32);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x46575D), 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_radius(header, 6, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_remove_flag(header, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    create_label(header, "Measure", 14, 7, 0xE7ECEE);
    osc_channel_measure_dialog_clear_btn = create_button(header, "Clear CH1", DIALOG_W - 132, 4, 86, 24);
    osc_channel_measure_dialog_close_btn = create_button(header, "X", DIALOG_W - 40, 2, 34, 28);
    lv_obj_set_style_bg_color(osc_channel_measure_dialog_clear_btn, lv_color_hex(0x24343A), 0);
    lv_obj_set_style_bg_opa(osc_channel_measure_dialog_clear_btn, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(osc_channel_measure_dialog_clear_btn, lv_color_hex(0x58666D), 0);
    lv_obj_set_style_bg_opa(osc_channel_measure_dialog_close_btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(osc_channel_measure_dialog_close_btn, 0, 0);

    osc_channel_measure_dialog_tabs[OSC_MEASURE_TAB_VERTICAL] = create_button(s_dialog, "Vertical", 0, 32, 186, 34);
    osc_channel_measure_dialog_tabs[OSC_MEASURE_TAB_HORIZONTAL] = create_button(s_dialog, "Horizontal", 186, 32, 187, 34);
    osc_channel_measure_dialog_tabs[OSC_MEASURE_TAB_OTHER] = create_button(s_dialog, "Other", 373, 32, 187, 34);

    create_preview();
    create_measure_items();

    view_osc_channel_measure_dialog_update();
    view_osc_channel_measure_dialog_set_visible(false);
}

void view_osc_channel_measure_dialog_set_visible(bool visible)
{
    if (!osc_channel_measure_dialog_root) return;
    if (visible) {
        lv_obj_move_foreground(osc_channel_measure_dialog_root);
        lv_obj_clear_flag(osc_channel_measure_dialog_root, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(osc_channel_measure_dialog_root, LV_OBJ_FLAG_HIDDEN);
    }
}

bool view_osc_channel_measure_dialog_is_visible(void)
{
    return osc_channel_measure_dialog_root &&
           !lv_obj_has_flag(osc_channel_measure_dialog_root, LV_OBJ_FLAG_HIDDEN);
}

void view_osc_channel_measure_dialog_update(void)
{
    if (!s_dialog) return;

    osc_state_t state;
    osc_data_snapshot(&state);
    ui_channel_t channel = state.selected_channel;
    if (channel >= UI_CH_COUNT) channel = UI_CH_1;
    uint32_t color = channel_color(channel);
    osc_measure_tab_t tab = model_osc_channel_measure_dialog_get_tab();
    if (tab >= OSC_MEASURE_TAB_COUNT) tab = OSC_MEASURE_TAB_VERTICAL;

    for (int i = 0; i < OSC_MEASURE_TAB_COUNT; i++) {
        style_tab(osc_channel_measure_dialog_tabs[i], i == tab);
    }

    for (int ch = 0; ch < UI_CH_COUNT; ch++) {
        style_source_button(osc_channel_measure_dialog_source_a_btns[ch], ch == channel,
                            channel_color((ui_channel_t)ch));
        style_source_button(osc_channel_measure_dialog_source_b_btns[ch], ch == UI_CH_2,
                            channel_color((ui_channel_t)ch));
    }

    bool two_source = tab == OSC_MEASURE_TAB_OTHER;
    if (two_source) {
        lv_obj_clear_flag(s_source_b_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(osc_channel_measure_dialog_source_b_btns[UI_CH_1], LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(osc_channel_measure_dialog_source_b_btns[UI_CH_2], LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_source_b_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(osc_channel_measure_dialog_source_b_btns[UI_CH_1], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(osc_channel_measure_dialog_source_b_btns[UI_CH_2], LV_OBJ_FLAG_HIDDEN);
    }

    uint16_t meas_types = state.meas_types[channel];
    if (osc_channel_measure_dialog_clear_btn) {
        char clear_text[16];
        snprintf(clear_text, sizeof(clear_text), "Clear CH%d", channel + 1);
        lv_label_set_text(lv_obj_get_child(osc_channel_measure_dialog_clear_btn, 0), clear_text);
        lv_obj_set_style_border_color(osc_channel_measure_dialog_clear_btn,
                                      lv_color_hex(meas_types ? color : 0x58666D), 0);
        lv_obj_set_style_text_color(lv_obj_get_child(osc_channel_measure_dialog_clear_btn, 0),
                                    lv_color_hex(meas_types ? 0xF0F6F8 : 0x7A858A), 0);
    }

    for (int i = 0; i < OSC_CHANNEL_MEASURE_ITEM_COUNT; i++) {
        const char *text = s_item_text[tab][i];
        bool has_text = text && text[0] != '\0';
        int16_t meta_index = s_item_mask_index[tab][i];
        bool mapped = has_text && meta_index >= 0 && meta_index < OSC_MEAS_BTN_COUNT;
        bool selected = mapped && ((meas_types & OSC_MEAS_META[meta_index].mask) != 0);

        lv_label_set_text(s_item_labels[i], has_text ? text : "");
        if (has_text) lv_obj_clear_flag(osc_channel_measure_dialog_items[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(osc_channel_measure_dialog_items[i], LV_OBJ_FLAG_HIDDEN);

        lv_obj_set_style_border_color(osc_channel_measure_dialog_items[i],
                                      lv_color_hex(selected ? color : 0x2E3B40), 0);
        lv_obj_set_style_bg_color(osc_channel_measure_dialog_items[i],
                                  lv_color_hex(selected ? 0x243C3F : 0x1D2A2E), 0);
        lv_obj_set_style_text_color(s_item_labels[i],
                                    lv_color_hex(selected ? 0xF0F6F8 : 0x6F7C82), 0);
    }

    lv_obj_set_style_border_color(s_dialog, lv_color_hex(color), 0);
}

static void osc_channel_measure_dialog_init_cb(lv_obj_t *screen)
{
    osc_data_init_once();
    model_osc_channel_measure_dialog_init();
    view_osc_channel_measure_dialog_init(screen);
}

static void osc_channel_measure_dialog_update_cb(void)
{
    if (model_osc_channel_measure_dialog_get_visible()) view_osc_channel_measure_dialog_update();
}

UI_MODULE_REGISTER(osc_channel_measure_dialog) = {
    .name = "osc_channel_measure_dialog",
    .init = osc_channel_measure_dialog_init_cb,
    .update = osc_channel_measure_dialog_update_cb,
    .event_init = event_init_osc_channel_measure_dialog,
    .update_period_ms = 50,
};
