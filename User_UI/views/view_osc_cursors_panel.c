#include "view_osc_cursors_panel.h"
#include "../common/ui_units.h"
#include "view_osc_main_area.h"
#include "models/model_osc_toolbar_panel.h"
#include "presenters/presenter_osc_cursors_panel.h"
#include "core/ui_module.h"
#include "data/osc_data.h"

lv_obj_t *osc_cursors_panel_obj;
lv_obj_t *cursor_data_label[cursor_data_count];
lv_obj_t *cursor_value_container;
/**
 * 创建设置界面容器
 * @param parent 父容器
 * @return 创建的设置界面容器
 */
static lv_obj_t *create_settings_container(lv_obj_t *parent)
{
    lv_obj_t *container = lv_obj_create(parent);
    lv_obj_set_size(container, 140, 360);
    lv_obj_set_style_bg_color(container, lv_color_hex(UI_COLOR_BG_PANEL), 0);
    lv_obj_set_style_border_color(container, lv_color_hex(UI_COLOR_BG_MAIN), 0);
    lv_obj_set_style_border_width(container, 0, 0);
    lv_obj_set_style_pad_all(container, 0, 0);
    lv_obj_set_style_radius(container, 0, 0);
    lv_obj_align(container, LV_ALIGN_TOP_LEFT, 0, 0);

    lv_obj_remove_flag(container, LV_OBJ_FLAG_SCROLLABLE);
    return container;
}

/**
 * 创建示波器光标设置组件
 * @param parent 父容器
 * @param x X轴位置
 * @param y Y轴位置
 * @return 创建的按钮对象
 */
static lv_obj_t *view_create_osc_cursor_setting_buttom(lv_obj_t *parent, const char *label, int32_t x, int32_t y)
{
    lv_obj_t *x_arrow_label = lv_label_create(parent);
    lv_label_set_text(x_arrow_label, LV_SYMBOL_PREV " " LV_SYMBOL_NEXT);
    lv_obj_set_style_text_color(x_arrow_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(x_arrow_label, LV_ALIGN_TOP_MID, x + 10, y);

    lv_obj_t *y_arrow_label = lv_label_create(parent);
    lv_label_set_text(y_arrow_label, LV_SYMBOL_PREV " " LV_SYMBOL_NEXT);
    lv_obj_set_style_text_color(y_arrow_label, lv_color_hex(UI_COLOR_BTN_DIM), 0);
    lv_obj_align(y_arrow_label, LV_ALIGN_TOP_MID, x - 25, y + 27);
    lv_obj_set_style_transform_rotation(y_arrow_label, 900, 0);

    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, 100, 40);
    lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COLOR_BG_PANEL), 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(UI_COLOR_BTN_DIM), 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_radius(btn, 2, 0);
    lv_obj_align(btn, LV_ALIGN_TOP_MID, x + 15, y + 20);

    lv_obj_t *btn_label = lv_label_create(btn);
    lv_label_set_text(btn_label, label);
    lv_obj_set_style_text_color(btn_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(btn_label, LV_ALIGN_CENTER, 0, 0);

    return btn;
}

/**
 * 创建示波器光标值容器
 * @param parent 父容器
 * @param x X轴位置
 * @param y Y轴位置
 * @return 创建的光标值容器对象
 */
static lv_obj_t *view_create_osc_cursor_value_container(lv_obj_t *parent, int32_t x, int32_t y)
{
    lv_obj_t *cursor_value_container = lv_obj_create(parent);
    lv_obj_set_size(cursor_value_container, 130, 100);
    lv_obj_set_style_bg_color(cursor_value_container, lv_color_hex(UI_COLOR_BG_PANEL), 0);
    lv_obj_set_style_border_color(cursor_value_container, lv_color_hex(UI_COLOR_BTN_DIM), 0);
    lv_obj_set_style_shadow_width(cursor_value_container, 0, 0);
    lv_obj_set_style_border_width(cursor_value_container, 1, 0);
    lv_obj_set_style_radius(cursor_value_container, 2, 0);
    lv_obj_align(cursor_value_container, LV_ALIGN_TOP_MID, x, y);
    lv_obj_set_style_pad_top(cursor_value_container, 0, 0);

    for (int i = 0; i < 7; i++)
    {
        cursor_data_label[i] = lv_label_create(cursor_value_container);
        lv_obj_set_style_text_color(cursor_data_label[i], lv_color_hex(UI_BTN_COLOR_WHITE), 0);

        lv_label_set_text_fmt(cursor_data_label[i], "%s: --", OSC_CURSOR_META[i].name);
        lv_obj_align(cursor_data_label[i], LV_ALIGN_TOP_MID, 0, i * 20);
    }

    return cursor_value_container;
}

/**
 * 创建光标设置界面
 * @param parent 父容器
 * @return 创建的光标设置界面容器
 */
lv_obj_t *view_create_osc_cursors_panel(lv_obj_t *parent)
{
    lv_obj_t *container = create_settings_container(parent);

    // 创建第一个光标设置
    view_create_osc_cursor_setting_buttom(container, "AX  ____", 0, 100);

    // 创建第二个光标设置
    view_create_osc_cursor_setting_buttom(container, "BX  ----", 0, 165);

    // 创建光标值容器
    cursor_value_container = view_create_osc_cursor_value_container(container, 5, 230);

    return container;
}

void view_update_osc_cursors_panel_axis(cursor_index_t cursor_index, axis_t axis)
{
    switch (cursor_index)
    {
    case CursorA:
        lv_obj_t *btn1 = lv_obj_get_child(osc_cursors_panel_obj, 2);
        lv_obj_t *btn_label1 = lv_obj_get_child(btn1, 0);
        switch (axis)
        {
        case X:
            lv_label_set_text(btn_label1, "AX  ____");
            lv_obj_set_style_text_color(lv_obj_get_child(osc_cursors_panel_obj, 0), lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_text_color(lv_obj_get_child(osc_cursors_panel_obj, 1), lv_color_hex(UI_COLOR_BTN_DIM), 0);
            break;
        case Y:
            lv_label_set_text(btn_label1, "AY  ____");
            lv_obj_set_style_text_color(lv_obj_get_child(osc_cursors_panel_obj, 0), lv_color_hex(UI_COLOR_BTN_DIM), 0);
            lv_obj_set_style_text_color(lv_obj_get_child(osc_cursors_panel_obj, 1), lv_color_hex(0xFFFFFF), 0);
            break;
        default:
            break;
        }
        break;
    case CursorB:
        lv_obj_t *btn2 = lv_obj_get_child(osc_cursors_panel_obj, 5);
        lv_obj_t *btn_label2 = lv_obj_get_child(btn2, 0);
        switch (axis)
        {
        case X:
            lv_label_set_text(btn_label2, "BX  ----");
            lv_obj_set_style_text_color(lv_obj_get_child(osc_cursors_panel_obj, 3), lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_text_color(lv_obj_get_child(osc_cursors_panel_obj, 4), lv_color_hex(UI_COLOR_BTN_DIM), 0);
            break;
        case Y:
            lv_label_set_text(btn_label2, "BY  ----");
            lv_obj_set_style_text_color(lv_obj_get_child(osc_cursors_panel_obj, 3), lv_color_hex(UI_COLOR_BTN_DIM), 0);
            lv_obj_set_style_text_color(lv_obj_get_child(osc_cursors_panel_obj, 4), lv_color_hex(0xFFFFFF), 0);
            break;
        default:
            break;
        }
        break;
    default:
        break;
    }
}

/**
 * 更新光标设置界面控件的边框颜色
 * @param container 光标设置界面容器
 */
void view_update_osc_cursors_panel_border_color()
{

    lv_obj_t *btn1 = lv_obj_get_child(osc_cursors_panel_obj, 2);
    lv_obj_t *btn2 = lv_obj_get_child(osc_cursors_panel_obj, 5);
    cursor_value_container = lv_obj_get_child(osc_cursors_panel_obj, 6);

    osc_state_t s;
    osc_data_snapshot(&s);
    uint32_t color = osc_data_channel_color(s.selected_channel);

    // 更新按钮的边框颜色
    if (btn1) lv_obj_set_style_border_color(btn1, lv_color_hex(color), 0);
    if (btn2) lv_obj_set_style_border_color(btn2, lv_color_hex(color), 0);
    if (cursor_value_container) {
        lv_obj_set_style_border_color(cursor_value_container, lv_color_hex(color), 0);
    }
}

/**
 * 更新光标设置界面
 */
void view_update_osc_cursors_panel(void)
{
    static uint32_t s_last_seen_version = 0;
    uint32_t v = osc_data_get_version();
    if (v == s_last_seen_version) return;
    s_last_seen_version = v;

    osc_state_t s;
    osc_data_snapshot(&s);
    channel_index_t ch = s.selected_channel;
    if (ch >= CHANNEL_COUNT) return;
    if (!s.cursor_enabled[CursorA] && !s.cursor_enabled[CursorB]) return;

    for (int i = 0; i < cursor_data_count; i++) {
        lv_label_set_val_auto(cursor_data_label[i],
                              OSC_CURSOR_META[i].measure_type,
                              OSC_CURSOR_META[i].name,
                              s.cursor_value[ch][i],
                              4);
    }
}

static void osc_cursors_panel_update_cb(void)
{
    model_update_osc_cursors_panel();
    view_update_osc_cursors_panel();
}

UI_MODULE_REGISTER(osc_cursors_panel) = {
    .name             = "osc_cursors_panel",
    .init             = NULL,  /* container 由 view_osc_toolbar_panel 创建（commit 10 迁移） */
    .update           = osc_cursors_panel_update_cb,
    .event_init       = event_init_osc_cursors_panel,
    .update_period_ms = 100,
};
