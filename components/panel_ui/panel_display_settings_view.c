#include "panel_display_settings_view.h"

#include <stdio.h>

#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum { PAGE_MARGIN = 16, PAGE_WIDTH = 448 };

static void timeout_options(char *output, size_t capacity)
{
    size_t used = 0;
    if (!output || capacity == 0) return;
    output[0] = '\0';
    for (unsigned index = 0; index < PANEL_DISPLAY_TIMEOUT_COUNT; ++index) {
        const int written = snprintf(
            output + used, capacity - used, "%s%s", index ? "\n" : "",
            panel_display_timeout_label((panel_display_timeout_t)index));
        if (written < 0 || (size_t)written >= capacity - used) {
            output[capacity - 1] = '\0';
            return;
        }
        used += (size_t)written;
    }
}

void panel_display_settings_view_create(
    panel_display_settings_t settings, lv_event_cb_t back_callback,
    lv_event_cb_t save_callback, panel_display_settings_handles_t *handles)
{
    if (!handles) return;
    *handles = (panel_display_settings_handles_t){0};
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back_callback, LV_SYMBOL_POWER,
                        PANEL_COLOR_INFO, false, NULL, NULL, NULL);

    panel_widget_page_heading(screen, "DISPLAY", "Screen and menu timers");
    lv_obj_t *label = panel_widget_label(
        screen, "TURN SCREEN OFF AFTER", panel_theme_font_label(),
        PANEL_COLOR_MUTED);
    lv_obj_set_pos(label, PAGE_MARGIN, 128);

    handles->timeout = lv_dropdown_create(screen);
    lv_obj_set_pos(handles->timeout, PAGE_MARGIN, 156);
    lv_obj_set_size(handles->timeout, PAGE_WIDTH, 52);
    panel_theme_style_field(handles->timeout);
    char options[96];
    timeout_options(options, sizeof(options));
    lv_dropdown_set_options(handles->timeout, options);
    lv_dropdown_set_selected(
        handles->timeout,
        (uint16_t)settings.screen);

    label = panel_widget_label(screen, "RETURN TO HOME AFTER", panel_theme_font_label(),
                               PANEL_COLOR_MUTED);
    lv_obj_set_pos(label, PAGE_MARGIN, 221);
    handles->menu_timeout = lv_dropdown_create(screen);
    lv_obj_set_pos(handles->menu_timeout, PAGE_MARGIN, 248);
    lv_obj_set_size(handles->menu_timeout, PAGE_WIDTH, 52);
    panel_theme_style_field(handles->menu_timeout);
    lv_dropdown_set_options_static(handles->menu_timeout, "Off\n5 seconds\n15 seconds\n30 seconds");
    lv_dropdown_set_selected(handles->menu_timeout, (uint16_t)settings.menu);

    lv_obj_t *detail = panel_widget_label(
        screen,
        "Idle menus return to Home. Setup and edits stay open.",
        panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(detail, PAGE_MARGIN, 316);
    lv_obj_set_width(detail, PAGE_WIDTH);

    handles->save = lv_btn_create(screen);
    lv_obj_set_pos(handles->save, PAGE_MARGIN, 358);
    lv_obj_set_size(handles->save, PAGE_WIDTH, 54);
    panel_widget_style_primary_button(handles->save);
    lv_obj_t *save_text = panel_widget_label(
        handles->save, "SAVE DISPLAY SETTINGS", panel_theme_font_body(),
        PANEL_COLOR_BACKGROUND);
    lv_obj_center(save_text);
    lv_obj_add_event_cb(handles->save, save_callback, LV_EVENT_CLICKED, NULL);

    handles->status = panel_widget_label(
        screen, "Top button turns the screen on or off",
        panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(handles->status, PAGE_MARGIN, 428);
    lv_obj_set_width(handles->status, PAGE_WIDTH);
    lv_obj_set_style_text_align(handles->status, LV_TEXT_ALIGN_CENTER, 0);
}
