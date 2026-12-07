#include "panel_arrange_view.h"

#include "dashboard_layout.h"
#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum {
    ACTION_Y = 408,
    ACTION_WIDTH = 132,
    ACTION_HEIGHT = 48,
};

static lv_obj_t *action_button(lv_obj_t *screen, lv_coord_t x,
                               const char *text, panel_color_t color,
                               lv_event_cb_t callback)
{
    lv_obj_t *button = lv_btn_create(screen);
    lv_obj_set_pos(button, x, ACTION_Y);
    lv_obj_set_size(button, ACTION_WIDTH, ACTION_HEIGHT);
    if (color == PANEL_COLOR_BRAND) panel_widget_style_primary_button(button);
    else panel_widget_style_button(button, color);
    if (callback) lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = panel_widget_label(
        button, text, panel_theme_font_body(),
        color == PANEL_COLOR_BRAND ? PANEL_COLOR_BACKGROUND : PANEL_COLOR_TEXT);
    lv_obj_center(label);
    return button;
}

void panel_arrange_view_create(const panel_arrange_tile_t *tiles,
                               size_t tile_count, bool dirty, bool saving,
                               lv_event_cb_t cancel_callback,
                               lv_event_cb_t save_callback,
                               lv_event_cb_t tile_callback,
                               panel_arrange_view_handles_t *handles)
{
    if (!handles) return;
    *handles = (panel_arrange_view_handles_t){0};
    const dashboard_layout_t layout = dashboard_layout_for_count(9);
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, cancel_callback, NULL,
                        PANEL_COLOR_BRAND, false, NULL, NULL, NULL);
    lv_obj_t *heading = panel_widget_label(
        screen, "Arrange controls", &lv_font_montserrat_28, PANEL_COLOR_TEXT);
    lv_obj_set_pos(heading, layout.origin_x + 2, 53);

    handles->target = lv_obj_create(screen);
    lv_obj_set_size(handles->target, layout.tile_width + 4,
                    layout.tile_height + 4);
    lv_obj_set_style_radius(handles->target, 12, 0);
    lv_obj_set_style_bg_opa(handles->target, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(handles->target, 3, 0);
    lv_obj_set_style_border_color(
        handles->target, panel_theme_color(PANEL_COLOR_BRAND), 0);
    lv_obj_set_style_pad_all(handles->target, 0, 0);
    lv_obj_clear_flag(handles->target,
                      LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(handles->target, LV_OBJ_FLAG_HIDDEN);

    for (size_t index = 0; index < 9; ++index) {
        const uint8_t column = index % layout.columns;
        const uint8_t row = index / layout.columns;
        const lv_coord_t x =
            layout.origin_x +
            column * (layout.tile_width + layout.horizontal_gap);
        const lv_coord_t y =
            layout.origin_y + row * (layout.tile_height + layout.vertical_gap);

        lv_obj_t *slot = lv_obj_create(screen);
        handles->slots[index] = slot;
        lv_obj_set_pos(slot, x - 2, y - 2);
        lv_obj_set_size(slot, layout.tile_width + 4, layout.tile_height + 4);
        lv_obj_set_style_radius(slot, 12, 0);
        lv_obj_set_style_bg_opa(slot, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(slot, 2, 0);
        lv_obj_set_style_border_color(
            slot, panel_theme_color(PANEL_COLOR_MUTED), 0);
        lv_obj_set_style_pad_all(slot, 0, 0);
        lv_obj_clear_flag(slot, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

        char slot_number[8];
        lv_snprintf(slot_number, sizeof(slot_number), "%u",
                    (unsigned)(index + 1));
        lv_obj_t *slot_label = panel_widget_label(
            slot, slot_number, panel_theme_font_caption(), PANEL_COLOR_TEXT);
        lv_obj_set_pos(slot_label, 9, 9);
        lv_obj_set_style_bg_color(
            slot_label, panel_theme_color(PANEL_COLOR_SURFACE), 0);
        lv_obj_set_style_bg_opa(slot_label, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_hor(slot_label, 3, 0);
        lv_obj_set_style_radius(slot_label, 4, 0);

    }

    for (size_t index = 0; index < tile_count && index < 9; ++index) {
        if (tiles[index].slot == 0 || tiles[index].slot > 9) continue;
        const size_t position = tiles[index].slot - 1;
        const uint8_t column = position % layout.columns;
        const uint8_t row = position / layout.columns;
        const lv_coord_t x =
            layout.origin_x +
            column * (layout.tile_width + layout.horizontal_gap);
        const lv_coord_t y =
            layout.origin_y + row * (layout.tile_height + layout.vertical_gap);

        lv_obj_t *card = lv_obj_create(screen);
        handles->cards[index] = card;
        lv_obj_set_pos(card, x, y);
        lv_obj_set_size(card, layout.tile_width, layout.tile_height);
        panel_theme_style_surface(card, false);
        lv_obj_set_style_pad_all(card, 8, 0);
        lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_border_color(
            card, panel_theme_color(PANEL_COLOR_DIVIDER), 0);
        if (tile_callback) {
            lv_obj_add_event_cb(card, tile_callback, LV_EVENT_PRESSED,
                                tiles[index].event_user_data);
            lv_obj_add_event_cb(card, tile_callback, LV_EVENT_PRESSING,
                                tiles[index].event_user_data);
            lv_obj_add_event_cb(card, tile_callback, LV_EVENT_RELEASED,
                                tiles[index].event_user_data);
            lv_obj_add_event_cb(card, tile_callback, LV_EVENT_PRESS_LOST,
                                tiles[index].event_user_data);
        }

        char order[8];
        lv_snprintf(order, sizeof(order), "%u", (unsigned)tiles[index].slot);
        lv_obj_t *number = panel_widget_label(
            card, order, panel_theme_font_caption(), PANEL_COLOR_BRAND);
        lv_obj_set_pos(number, 0, 0);
        lv_obj_t *handle = panel_widget_label(
            card, LV_SYMBOL_LIST, panel_theme_font_label(), PANEL_COLOR_MUTED);
        lv_obj_align(handle, LV_ALIGN_TOP_RIGHT, 0, -3);
        lv_obj_t *name = panel_widget_label(
            card, tiles[index].name, panel_theme_font_body(), PANEL_COLOR_TEXT);
        lv_obj_set_pos(name, 0, 28);
        lv_obj_set_size(name, layout.tile_width - 16, 20);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_t *state = panel_widget_label(
            card, tiles[index].offline ? "Offline" : "Drag to move",
            &lv_font_montserrat_14,
            tiles[index].offline ? PANEL_COLOR_WARNING : PANEL_COLOR_MUTED);
        lv_obj_set_pos(state, 0, 49);
        lv_obj_set_size(state, layout.tile_width - 16, 18);
        lv_label_set_long_mode(state, LV_LABEL_LONG_DOT);
    }

    handles->status = panel_widget_label(
        screen, saving ? "Saving order..."
                       : (dirty ? "Review the order, then Save"
                                : "Drag any control to a new position"),
        panel_theme_font_caption(),
        saving ? PANEL_COLOR_INFO : PANEL_COLOR_MUTED);
    lv_obj_set_pos(handles->status, 16, 365);
    lv_obj_set_width(handles->status, 448);
    lv_obj_set_style_text_align(handles->status, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t *cancel = action_button(screen, 96, "Cancel", PANEL_COLOR_MUTED,
                                     cancel_callback);
    handles->save = action_button(screen, 252, "Save", PANEL_COLOR_BRAND,
                                  save_callback);
    if (saving) {
        lv_obj_add_state(cancel, LV_STATE_DISABLED);
        lv_obj_add_state(handles->save, LV_STATE_DISABLED);
    } else if (!dirty) {
        lv_obj_add_state(handles->save, LV_STATE_DISABLED);
    }
}
