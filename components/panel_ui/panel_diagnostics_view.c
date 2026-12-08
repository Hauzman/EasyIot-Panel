#include "panel_diagnostics_view.h"

#include <stdio.h>
#include <string.h>

#include "easyiot_session.h"
#include "panel_storage.h"
#include "panel_theme.h"
#include "panel_ui_policy.h"
#include "panel_ui_widgets.h"

enum {
    PAGE_MARGIN = 16,
    PAGE_WIDTH = 448,
    CARD_PADDING = 8,
    FIRST_VALUE_Y = 19,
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

static lv_obj_t *add_value(lv_obj_t *card, unsigned row, const char *name)
{
    const lv_coord_t y = FIRST_VALUE_Y + row * VALUE_ROW_HEIGHT;
    lv_obj_t *key = panel_widget_label(
        card, name, panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(key, 0, y);
    lv_obj_t *label = panel_widget_label(
        card, "--", panel_theme_font_label(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(label, 178, y);
    lv_obj_set_width(label, 240);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_RIGHT, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    return label;
}

void panel_diagnostics_view_create(panel_diagnostics_handles_t *handles, lv_event_cb_t back)
{
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back, NULL, PANEL_COLOR_MUTED, false, NULL,
                        NULL, &handles->badge);
    lv_obj_add_flag(handles->badge, LV_OBJ_FLAG_HIDDEN);
    panel_widget_page_heading_with_detail(screen, "Diagnostics", "Reading panel status...",
                                         &handles->sensor_status);
    lv_obj_t *system = create_card(screen, 110, 119, "SYSTEM");
    handles->firmware = add_value(system, 0, "Firmware");
    handles->uptime = add_value(system, 1, "Uptime");
    handles->heap = add_value(system, 2, "Free / largest block");
    handles->stack = add_value(system, 3, "Stack headroom");

    lv_obj_t *wifi = create_card(screen, 234, 98, "WI-FI");
    handles->wifi = add_value(wifi, 0, "Current state");
    handles->networks = add_value(wifi, 1, "Saved networks");
    handles->wifi_issue = add_value(wifi, 2, "Last issue");

    lv_obj_t *local = create_card(screen, 337, 128, "LOCAL CONTROL");
    handles->boards = add_value(local, 0, "Boards");
    handles->slots = add_value(local, 1, "Home slots");
    handles->recoveries = add_value(local, 2, "Recoveries");
    handles->local_issue = add_value(local, 3, "Last issue");
}

static void update_value(lv_obj_t *label, const char *value, panel_color_t color)
{
    if (strcmp(lv_label_get_text(label), value)) lv_label_set_text(label, value);
    const lv_color_t next = panel_theme_color(color);
    if (lv_obj_get_style_text_color(label, 0).full != next.full)
        lv_obj_set_style_text_color(label, next, 0);
}

void panel_diagnostics_view_refresh(panel_diagnostics_handles_t *handles,
                                    const panel_ui_diagnostics_t *diagnostics)
{
    if (lv_obj_has_flag(handles->badge, LV_OBJ_FLAG_HIDDEN)) {
        lv_label_set_text(handles->badge, diagnostics->verbose_enabled ? "DEBUG" : "SAFE");
        panel_theme_style_badge(handles->badge, diagnostics->verbose_enabled ?
                                PANEL_COLOR_WARNING : PANEL_COLOR_HEALTHY);
        lv_obj_clear_flag(handles->badge, LV_OBJ_FLAG_HIDDEN);
    }
    char subtitle[64] = "Waiting for local sensor readings";
    if (diagnostics->environment_link_state ==
        PANEL_ENVIRONMENT_LINK_LIVE) {
        snprintf(subtitle, sizeof(subtitle),
                 "Local sensors: %u of %u readings fresh",
                 (unsigned)diagnostics->environment_fresh_kind_count,
                 PANEL_ENVIRONMENT_KIND_COUNT);
    } else if (diagnostics->environment_link_state ==
               PANEL_ENVIRONMENT_LINK_STALE) {
        snprintf(subtitle, sizeof(subtitle),
                 "Local sensor readings are stale");
    }
    update_value(handles->sensor_status, subtitle, PANEL_COLOR_MUTED);

    char value[64];
    snprintf(value, sizeof(value), "v%s",
             diagnostics->firmware_version ? diagnostics->firmware_version
                                           : "unknown");
    update_value(handles->firmware, value, PANEL_COLOR_TEXT);
    if (!panel_ui_format_uptime(diagnostics->uptime_seconds, value,
                                sizeof(value)))
        snprintf(value, sizeof(value), "unknown");
    update_value(handles->uptime, value, PANEL_COLOR_TEXT);
    snprintf(value, sizeof(value), "%lu / %lu KiB",
             (unsigned long)(diagnostics->internal_free_bytes / 1024U),
             (unsigned long)(diagnostics->internal_largest_block_bytes /
                             1024U));
    update_value(handles->heap, value, PANEL_COLOR_TEXT);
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
    update_value(handles->stack, value, stack_color);

    const panel_color_t wifi_color =
        diagnostics->wifi_state == PANEL_WIFI_ONLINE
            ? PANEL_COLOR_HEALTHY
            : (diagnostics->wifi_state == PANEL_WIFI_AUTH_FAILED ||
               diagnostics->wifi_state == PANEL_WIFI_FAILED)
                  ? PANEL_COLOR_ERROR
                  : PANEL_COLOR_WARNING;
    update_value(handles->wifi, panel_ui_wifi_state_text(diagnostics->wifi_state), wifi_color);
    snprintf(value, sizeof(value), "%u of %u  |  %lu %s",
             (unsigned)diagnostics->wifi_saved_network_count,
             PANEL_WIFI_CREDENTIAL_MAX,
             (unsigned long)diagnostics->wifi_reconnect_count,
             diagnostics->wifi_reconnect_count == 1 ? "retry" : "retries");
    update_value(handles->networks, value, PANEL_COLOR_TEXT);
    update_value(handles->wifi_issue, panel_ui_wifi_issue_text(diagnostics->wifi_last_issue),
              diagnostics->wifi_last_issue == PANEL_WIFI_ISSUE_NONE
                  ? PANEL_COLOR_MUTED
                  : PANEL_COLOR_WARNING);

    snprintf(value, sizeof(value), "%u/%u active | %u saved",
             (unsigned)diagnostics->active_sessions,
             EASYIOT_SESSION_ACTIVE_MAX,
             (unsigned)diagnostics->saved_devices);
    update_value(handles->boards, value,
              diagnostics->active_sessions ? PANEL_COLOR_HEALTHY
                                           : PANEL_COLOR_MUTED);
    snprintf(value, sizeof(value), "%u / %u",
             (unsigned)diagnostics->dashboard_controls,
             PANEL_UI_DASHBOARD_CONTROL_MAX);
    update_value(handles->slots, value, PANEL_COLOR_BRAND);
    snprintf(value, sizeof(value), "%lu stream | %lu busy",
             (unsigned long)diagnostics->local_reconnect_count,
             (unsigned long)diagnostics->local_busy_recovery_count);
    update_value(handles->recoveries, value, PANEL_COLOR_TEXT);
    update_value(handles->local_issue, panel_ui_session_issue_text(diagnostics->local_last_issue),
              diagnostics->local_last_issue == EASYIOT_SESSION_ISSUE_NONE
                  ? PANEL_COLOR_MUTED
                  : PANEL_COLOR_WARNING);
}
