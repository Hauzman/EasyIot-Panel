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
    CARD_PADDING = 10,
    FIRST_VALUE_Y = 20,
    VALUE_ROW_HEIGHT = 22,
};

static lv_obj_t *create_card(lv_obj_t *screen, lv_coord_t y,
                             lv_coord_t height, const char *title)
{
    lv_obj_t *card = lv_obj_create(screen);
    lv_obj_set_pos(card, PAGE_MARGIN, y);
    lv_obj_set_size(card, PAGE_WIDTH, height);
    panel_theme_style_surface(card, false);
    lv_obj_set_style_pad_all(card, CARD_PADDING, 0);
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
    char subtitle[64] = "Redacted local panel status";
    if (diagnostics->environment_link_state ==
        PANEL_ENVIRONMENT_LINK_LIVE) {
        snprintf(subtitle, sizeof(subtitle),
                 "Redacted | RP2040 LIVE %u/%u",
                 (unsigned)diagnostics->environment_fresh_kind_count,
                 PANEL_ENVIRONMENT_KIND_COUNT);
    } else if (diagnostics->environment_link_state ==
               PANEL_ENVIRONMENT_LINK_STALE) {
        snprintf(subtitle, sizeof(subtitle),
                 "Redacted | RP2040 STALE");
    }
    panel_widget_page_heading(screen, LV_SYMBOL_SETTINGS "  DIAGNOSTICS",
                              subtitle);

    char value[64];
    lv_obj_t *system = create_card(screen, 102, 126, "SYSTEM");
    snprintf(value, sizeof(value), "v%s",
             diagnostics->firmware_version ? diagnostics->firmware_version
                                           : "unknown");
    add_value(system, FIRST_VALUE_Y, "Firmware", value, PANEL_COLOR_TEXT);
    if (!panel_ui_format_uptime(diagnostics->uptime_seconds, value,
                                sizeof(value)))
        snprintf(value, sizeof(value), "unknown");
    add_value(system, FIRST_VALUE_Y + VALUE_ROW_HEIGHT, "Uptime", value,
              PANEL_COLOR_TEXT);
    snprintf(value, sizeof(value), "%lu / %lu KiB",
             (unsigned long)(diagnostics->internal_free_bytes / 1024U),
             (unsigned long)(diagnostics->internal_largest_block_bytes /
                             1024U));
    add_value(system, FIRST_VALUE_Y + (VALUE_ROW_HEIGHT * 2), "Free / largest",
              value, PANEL_COLOR_HEALTHY);
    if (diagnostics->internal_task_count) {
        snprintf(value, sizeof(value), "%lu KiB | %s %lu B",
                 (unsigned long)(diagnostics->internal_task_stack_headroom_bytes /
                                 1024U),
                 diagnostics->internal_task_min_name,
                 (unsigned long)diagnostics->internal_task_min_headroom_bytes);
    } else {
        snprintf(value, sizeof(value), "unavailable");
    }
    const panel_color_t stack_color =
        !diagnostics->internal_task_count
            ? PANEL_COLOR_MUTED
            : diagnostics->internal_task_min_headroom_bytes < 512U
                  ? PANEL_COLOR_ERROR
                  : diagnostics->internal_task_min_headroom_bytes < 1024U
                        ? PANEL_COLOR_WARNING
                        : PANEL_COLOR_HEALTHY;
    add_value(system, FIRST_VALUE_Y + (VALUE_ROW_HEIGHT * 3), "Stack headroom",
              value, stack_color);

    lv_obj_t *wifi = create_card(screen, 232, 104, "WI-FI RECOVERY");
    const panel_color_t wifi_color =
        diagnostics->wifi_state == PANEL_WIFI_ONLINE
            ? PANEL_COLOR_HEALTHY
            : (diagnostics->wifi_state == PANEL_WIFI_AUTH_FAILED ||
               diagnostics->wifi_state == PANEL_WIFI_FAILED)
                  ? PANEL_COLOR_ERROR
                  : PANEL_COLOR_WARNING;
    add_value(wifi, FIRST_VALUE_Y, "Current state",
              panel_ui_wifi_state_text(diagnostics->wifi_state), wifi_color);
    snprintf(value, sizeof(value), "%u/%u saved | %lu retry",
             (unsigned)diagnostics->wifi_saved_network_count,
             PANEL_WIFI_CREDENTIAL_MAX,
             (unsigned long)diagnostics->wifi_reconnect_count);
    add_value(wifi, FIRST_VALUE_Y + VALUE_ROW_HEIGHT, "Networks", value,
              diagnostics->wifi_reconnect_count ? PANEL_COLOR_WARNING
                  : diagnostics->wifi_saved_network_count
                      ? PANEL_COLOR_HEALTHY
                      : PANEL_COLOR_MUTED);
    add_value(wifi, FIRST_VALUE_Y + (VALUE_ROW_HEIGHT * 2), "Last issue",
              panel_ui_wifi_issue_text(diagnostics->wifi_last_issue),
              diagnostics->wifi_last_issue == PANEL_WIFI_ISSUE_NONE
                  ? PANEL_COLOR_MUTED
                  : PANEL_COLOR_WARNING);

    lv_obj_t *local = create_card(screen, 340, 130, "LOCAL CONTROL");
    snprintf(value, sizeof(value), "%u/%u active | %u saved",
             (unsigned)diagnostics->active_sessions,
             EASYIOT_SESSION_ACTIVE_MAX,
             (unsigned)diagnostics->saved_devices);
    add_value(local, FIRST_VALUE_Y, "Devices", value,
              diagnostics->active_sessions ? PANEL_COLOR_HEALTHY
                                           : PANEL_COLOR_MUTED);
    snprintf(value, sizeof(value), "%u / %u",
             (unsigned)diagnostics->dashboard_controls,
             PANEL_UI_DASHBOARD_CONTROL_MAX);
    add_value(local, FIRST_VALUE_Y + VALUE_ROW_HEIGHT, "Dashboard", value,
              PANEL_COLOR_BRAND);
    snprintf(value, sizeof(value), "%lu live | %lu busy",
             (unsigned long)diagnostics->local_reconnect_count,
             (unsigned long)diagnostics->local_busy_recovery_count);
    add_value(local, FIRST_VALUE_Y + (VALUE_ROW_HEIGHT * 2),
              "Recoveries", value,
              diagnostics->local_reconnect_count ||
                      diagnostics->local_busy_recovery_count
                  ? PANEL_COLOR_WARNING
                  : PANEL_COLOR_MUTED);
    add_value(local, FIRST_VALUE_Y + (VALUE_ROW_HEIGHT * 3), "Last issue",
              panel_ui_session_issue_text(diagnostics->local_last_issue),
              diagnostics->local_last_issue == EASYIOT_SESSION_ISSUE_NONE
                  ? PANEL_COLOR_MUTED
                  : PANEL_COLOR_WARNING);
}
