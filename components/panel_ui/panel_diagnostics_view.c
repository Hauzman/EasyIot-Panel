#include "panel_diagnostics_view.h"

#include <stdio.h>

#include "easyiot_session.h"
#include "panel_storage.h"
#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum {
    PAGE_MARGIN = 16,
    PAGE_WIDTH = 448,
};

void panel_diagnostics_view_create(const panel_ui_diagnostics_t *diagnostics,
                                   lv_event_cb_t back_callback)
{
    if (!diagnostics) return;

    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back_callback, "SAFE",
                        PANEL_COLOR_HEALTHY, NULL, NULL, NULL);
    panel_widget_page_heading(screen, "DIAGNOSTICS",
                              "Redacted local panel status");

    char lines[384];
    snprintf(lines, sizeof(lines),
             "Firmware        v%s\n"
             "Uptime          %lu s\n"
             "Free heap       %lu KiB\n"
             "Live devices    %u / %u\n"
             "Saved devices   %u / %u\n"
             "Dashboard       %u / %u\n"
             "Developer view  %s",
             diagnostics->firmware_version ? diagnostics->firmware_version
                                           : "unknown",
             (unsigned long)diagnostics->uptime_seconds,
             (unsigned long)(diagnostics->free_heap_bytes / 1024U),
             (unsigned)diagnostics->active_sessions,
             EASYIOT_SESSION_ACTIVE_MAX,
             (unsigned)diagnostics->saved_devices,
             PANEL_DEVICE_CREDENTIAL_MAX,
             (unsigned)diagnostics->dashboard_controls,
             PANEL_UI_DASHBOARD_CONTROL_MAX,
             diagnostics->verbose_enabled ? "enabled" : "disabled");
    lv_obj_t *summary = panel_widget_label(
        screen, lines, panel_theme_font_body(), PANEL_COLOR_TEXT);
    lv_obj_set_pos(summary, 28, 130);
    lv_obj_set_style_text_line_space(summary, 12, 0);

    lv_obj_t *note = panel_widget_label(
        screen,
        "No passwords, authorization data, or full network names are shown.",
        panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(note, PAGE_MARGIN, 410);
    lv_obj_set_width(note, PAGE_WIDTH);
    lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
}
