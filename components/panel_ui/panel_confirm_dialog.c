#include "panel_confirm_dialog.h"

#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum {
    SCREEN_WIDTH = 480,
    SCREEN_HEIGHT = 480,
    DIALOG_WIDTH = 408,
    DIALOG_HEIGHT = 220,
};

static lv_obj_t *dialog_button(lv_obj_t *dialog, lv_coord_t x, lv_coord_t y,
                               const char *text, panel_color_t color,
                               lv_event_cb_t callback)
{
    lv_obj_t *button = lv_btn_create(dialog);
    lv_obj_set_pos(button, x, y);
    lv_obj_set_size(button, 174, 48);
    if (color == PANEL_COLOR_BRAND) panel_widget_style_primary_button(button);
    else panel_widget_style_button(button, color);
    lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = panel_widget_label(
        button, text, panel_theme_font_label(),
        color == PANEL_COLOR_BRAND ? PANEL_COLOR_BACKGROUND : color);
    lv_obj_center(label);
    return button;
}

lv_obj_t *panel_confirm_dialog_create(lv_obj_t *screen,
                                      const char *title,
                                      const char *detail,
                                      const char *confirm_text,
                                      panel_color_t confirm_color,
                                      lv_event_cb_t cancel_callback,
                                      lv_event_cb_t confirm_callback)
{
    if (!screen || !cancel_callback || !confirm_callback) return NULL;

    lv_obj_t *overlay = lv_obj_create(screen);
    lv_obj_set_pos(overlay, 0, 0);
    lv_obj_set_size(overlay, SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_obj_set_style_radius(overlay, 0, 0);
    lv_obj_set_style_border_width(overlay, 0, 0);
    lv_obj_set_style_pad_all(overlay, 0, 0);
    lv_obj_set_style_bg_color(overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(overlay, LV_OPA_60, 0);
    lv_obj_clear_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(overlay, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(overlay, cancel_callback, LV_EVENT_CLICKED, NULL);

    lv_obj_t *dialog = lv_obj_create(overlay);
    lv_obj_set_size(dialog, DIALOG_WIDTH, DIALOG_HEIGHT);
    lv_obj_center(dialog);
    panel_theme_style_surface(dialog, true);
    lv_obj_set_style_pad_all(dialog, 16, 0);
    lv_obj_clear_flag(dialog,
                      LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_EVENT_BUBBLE);

    lv_obj_t *heading = panel_widget_label(
        dialog, title, panel_theme_font_title(), PANEL_COLOR_TEXT);
    lv_obj_set_pos(heading, 4, 2);
    lv_obj_set_width(heading, 368);
    lv_label_set_long_mode(heading, LV_LABEL_LONG_DOT);

    lv_obj_t *message = panel_widget_label(
        dialog, detail, panel_theme_font_body(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(message, 4, 48);
    lv_obj_set_width(message, 368);
    lv_obj_set_height(message, LV_SIZE_CONTENT);
    lv_label_set_long_mode(message, LV_LABEL_LONG_WRAP);

    lv_obj_update_layout(dialog);
    lv_coord_t button_y = 48 + lv_obj_get_height(message) + 16;
    if (button_y < 154) button_y = 154;
    lv_obj_set_height(dialog, DIALOG_HEIGHT + button_y - 154);
    dialog_button(dialog, 4, button_y, "CANCEL", PANEL_COLOR_MUTED, cancel_callback);
    dialog_button(dialog, 190, button_y, confirm_text, confirm_color,
                  confirm_callback);
    lv_obj_move_foreground(overlay);
    return overlay;
}
