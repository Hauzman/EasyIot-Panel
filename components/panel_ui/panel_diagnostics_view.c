#include "panel_diagnostics_view.h"

#include <stdio.h>

#include "easyiot_session.h"
#include "panel_storage.h"
#include "panel_theme.h"
#include "panel_ui_policy.h"
#include "panel_ui_widgets.h"

enum {
    PAGE_MARGIN = 16,
    PAGE_WIDTH = 448,
};

static lv_obj_t *create_card(lv_obj_t *screen, lv_coord_t y,
                             lv_coord_t height, const char *title)
{
    lv_obj_t *card = lv_obj_create(screen);
    lv_obj_set_pos(card, PAGE_MARGIN, y);
    lv_obj_set_size(card, PAGE_WIDTH, height);
    panel_theme_style_surface(card, false);
    lv_obj_set_style_pad_all(card, 12, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *heading = panel_widget_label(
        card, title, panel_theme_font_label(), PANEL_COLOR_MUTED);
    lv_obj_set_style_text_letter_space(heading, 2, 0);
    lv_obj_set_pos(heading, 0, 0);
    return card;
}

static void add_value(lv_obj_t *card, lv_coord_t y, const char *name,
                      const char *value, panel_color_t color)
{
    lv_obj_t *key = panel_widget_label(
        card, name, panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(key, 0, y);
    lv_obj_t *label = panel_widget_label(
        card, value, panel_theme_font_label(), color);
    lv_obj_set_pos(label, 178, y);
    lv_obj_set_width(label, 240);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_RIGHT, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
}

void panel_diagnostics_view_create(const panel_ui_diagnostics_t *diagnostics,
                                   lv_event_cb_t back_callback)
{
    if (!diagnostics) return;

    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back_callback,
                        diagnostics->verbose_enabled ? "DEBUG" : "SAFE",
                        diagnostics->verbose_enabled ? PANEL_COLOR_WARNING
                                                     : PANEL_COLOR_HEALTHY,
                        false, NULL, NULL, NULL);
    panel_widget_page_heading(screen, LV_SYMBOL_SETTINGS "  DIAGNOSTICS",
                              "Redacted local panel status");

    char value[64];
    lv_obj_t *system = create_card(screen, 102, 104, "SYSTEM");
    snprintf(value, sizeof(value), "v%s",
             diagnostics->firmware_version ? diagnostics->firmware_version
                                           : "unknown");
    add_value(system, 26, "Firmware", value, PANEL_COLOR_TEXT);
    if (!panel_ui_format_uptime(diagnostics->uptime_seconds, value,
                                sizeof(value)))
        snprintf(value, sizeof(value), "unknown");
    add_value(system, 52, "Uptime", value, PANEL_COLOR_TEXT);
    snprintf(value, sizeof(value), "%lu KiB",
             (unsigned long)(diagnostics->free_heap_bytes / 1024U));
    add_value(system, 78, "Free heap", value, PANEL_COLOR_HEALTHY);

    lv_obj_t *wifi = create_card(screen, 210, 104, "WI-FI RECOVERY");
    const panel_color_t wifi_color =
        diagnostics->wifi_state == PANEL_WIFI_ONLINE
            ? PANEL_COLOR_HEALTHY
            : (diagnostics->wifi_state == PANEL_WIFI_AUTH_FAILED ||
               diagnostics->wifi_state == PANEL_WIFI_FAILED)
                  ? PANEL_COLOR_ERROR
                  : PANEL_COLOR_WARNING;
    add_value(wifi, 26, "Current state",
              panel_ui_wifi_state_text(diagnostics->wifi_state), wifi_color);
    snprintf(value, sizeof(value), "%lu",
             (unsigned long)diagnostics->wifi_reconnect_count);
    add_value(wifi, 52, "Reconnects", value,
              diagnostics->wifi_reconnect_count ? PANEL_COLOR_WARNING
                                                : PANEL_COLOR_MUTED);
    add_value(wifi, 78, "Last issue",
              panel_ui_wifi_issue_text(diagnostics->wifi_last_issue),
              diagnostics->wifi_last_issue == PANEL_WIFI_ISSUE_NONE
                  ? PANEL_COLOR_MUTED
                  : PANEL_COLOR_WARNING);

    lv_obj_t *local = create_card(screen, 318, 104, "LOCAL CONTROL");
    snprintf(value, sizeof(value), "%u / %u",
             (unsigned)diagnostics->active_sessions,
             EASYIOT_SESSION_ACTIVE_MAX);
    add_value(local, 26, "Live devices", value,
              diagnostics->active_sessions ? PANEL_COLOR_HEALTHY
                                           : PANEL_COLOR_MUTED);
    snprintf(value, sizeof(value), "%u / %u",
             (unsigned)diagnostics->saved_devices,
             PANEL_DEVICE_CREDENTIAL_MAX);
    add_value(local, 52, "Saved devices", value, PANEL_COLOR_INFO);
    snprintf(value, sizeof(value), "%u / %u",
             (unsigned)diagnostics->dashboard_controls,
             PANEL_UI_DASHBOARD_CONTROL_MAX);
    add_value(local, 78, "Dashboard", value, PANEL_COLOR_BRAND);

    lv_obj_t *note = panel_widget_label(
        screen,
        "No passwords, authorization data, or full network names are shown.",
        panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(note, PAGE_MARGIN, 430);
    lv_obj_set_width(note, PAGE_WIDTH);
    lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
}
