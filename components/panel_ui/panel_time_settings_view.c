#include "panel_time_settings_view.h"

#include <stdio.h>

#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum {
    PAGE_MARGIN = 16,
    PAGE_WIDTH = 448,
};

static void timezone_options(char *output, size_t capacity)
{
    size_t used = 0;
    if (!output || capacity == 0) return;
    output[0] = '\0';
    for (unsigned index = 0; index < PANEL_TIMEZONE_COUNT; ++index) {
        const char *label = panel_timezone_label((panel_timezone_t)index);
        const int written = snprintf(output + used, capacity - used,
                                     "%s%s", index ? "\n" : "", label);
        if (written < 0 || (size_t)written >= capacity - used) {
            output[capacity - 1] = '\0';
            return;
        }
        used += (size_t)written;
    }
}

void panel_time_settings_view_create(
    panel_timezone_t timezone, lv_event_cb_t back_callback,
    lv_event_cb_t save_callback, panel_time_settings_handles_t *handles)
{
    if (!handles) return;
    *handles = (panel_time_settings_handles_t){0};
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back_callback, "NTP",
                        PANEL_COLOR_INFO, false, NULL, NULL, NULL);

    panel_widget_page_heading(screen, "Time", NULL);
    lv_obj_t *clock_card = lv_obj_create(screen);
    lv_obj_set_pos(clock_card, PAGE_MARGIN, 112);
    lv_obj_set_size(clock_card, PAGE_WIDTH, 78);
    panel_theme_style_surface(clock_card, false);
    lv_obj_set_style_pad_all(clock_card, 12, 0);
    lv_obj_clear_flag(clock_card, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *caption = panel_widget_label(clock_card, "Panel time",
        panel_theme_font_body(), PANEL_COLOR_TEXT);
    lv_obj_set_pos(caption, 0, 0);
    lv_obj_t *zone = panel_widget_label(clock_card, panel_timezone_label(timezone),
        panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(zone, 0, 27);
    lv_obj_t *clock = panel_widget_clock(clock_card, &lv_font_montserrat_28);
    lv_obj_align(clock, LV_ALIGN_RIGHT_MID, -4, 0);
    lv_obj_t *label = panel_widget_label(
        screen, "TIME ZONE", panel_theme_font_label(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(label, PAGE_MARGIN, 210);

    handles->timezone = lv_dropdown_create(screen);
    lv_obj_set_pos(handles->timezone, PAGE_MARGIN, 237);
    lv_obj_set_size(handles->timezone, PAGE_WIDTH, 52);
    panel_theme_style_picker(handles->timezone);
    char options[160];
    timezone_options(options, sizeof(options));
    lv_dropdown_set_options(handles->timezone, options);
    lv_dropdown_set_selected(
        handles->timezone,
        panel_timezone_valid(timezone) ? (uint16_t)timezone : 0);

    lv_obj_t *detail = panel_widget_label(
        screen,
        "The clock syncs automatically when internet is available.",
        panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(detail, PAGE_MARGIN, 308);
    lv_obj_set_width(detail, PAGE_WIDTH);

    handles->save = lv_btn_create(screen);
    lv_obj_set_pos(handles->save, PAGE_MARGIN, 358);
    lv_obj_set_size(handles->save, PAGE_WIDTH, 54);
    panel_widget_style_primary_button(handles->save);
    lv_obj_t *save_text = panel_widget_label(
        handles->save, "SAVE TIME ZONE", panel_theme_font_body(),
        PANEL_COLOR_BACKGROUND);
    lv_obj_center(save_text);
    lv_obj_add_event_cb(handles->save, save_callback, LV_EVENT_CLICKED, NULL);

    handles->status = panel_widget_label(
        screen, "",
        panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(handles->status, PAGE_MARGIN, 428);
    lv_obj_set_width(handles->status, PAGE_WIDTH);
    lv_obj_set_style_text_align(handles->status, LV_TEXT_ALIGN_CENTER, 0);
}
