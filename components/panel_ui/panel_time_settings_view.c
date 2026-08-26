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

    panel_widget_page_heading(screen, "TIME", "Automatic network clock");
    lv_obj_t *label = panel_widget_label(
        screen, "TIME ZONE", panel_theme_font_label(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(label, PAGE_MARGIN, 128);

    handles->timezone = lv_dropdown_create(screen);
    lv_obj_set_pos(handles->timezone, PAGE_MARGIN, 156);
    lv_obj_set_size(handles->timezone, PAGE_WIDTH, 52);
    panel_theme_style_field(handles->timezone);
    char options[160];
    timezone_options(options, sizeof(options));
    lv_dropdown_set_options(handles->timezone, options);
    lv_dropdown_set_selected(
        handles->timezone,
        panel_timezone_valid(timezone) ? (uint16_t)timezone : 0);

    lv_obj_t *detail = panel_widget_label(
        screen,
        "Time uses pool.ntp.org when internet is available.\n"
        "Local boards and controls never depend on clock sync.",
        panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(detail, PAGE_MARGIN, 226);
    lv_obj_set_width(detail, PAGE_WIDTH);

    handles->save = lv_btn_create(screen);
    lv_obj_set_pos(handles->save, PAGE_MARGIN, 306);
    lv_obj_set_size(handles->save, PAGE_WIDTH, 54);
    panel_widget_style_button(handles->save, PANEL_COLOR_BRAND);
    lv_obj_t *save_text = panel_widget_label(
        handles->save, "SAVE TIME ZONE", panel_theme_font_body(),
        PANEL_COLOR_BACKGROUND);
    lv_obj_center(save_text);
    lv_obj_add_event_cb(handles->save, save_callback, LV_EVENT_CLICKED, NULL);

    handles->status = panel_widget_label(
        screen, "Clock shows --:-- until synchronized",
        panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(handles->status, PAGE_MARGIN, 378);
    lv_obj_set_width(handles->status, PAGE_WIDTH);
    lv_obj_set_style_text_align(handles->status, LV_TEXT_ALIGN_CENTER, 0);
}
