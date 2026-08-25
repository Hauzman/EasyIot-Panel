#include "panel_dashboard_view.h"

#include <time.h>

#include "dashboard_layout.h"
#include "panel_clock.h"
#include "panel_environment_protocol.h"
#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum {
    ENVIRONMENT_Y = 360,
    ENVIRONMENT_HEIGHT = 108,
    ENVIRONMENT_VALUE_COUNT = 4,
};

static const char *const s_environment_names[ENVIRONMENT_VALUE_COUNT] = {
    "TEMP", "HUMIDITY", "CO2", "TVOC",
};

// Verified from Seeed's pinned Indicator D1Pro `indicator_basis` UI:
// temperature yellow, humidity blue, CO2 green, and tVOC orange.
static const uint32_t s_environment_colors[ENVIRONMENT_VALUE_COUNT] = {
    0xEEBF41, 0x4EACE4, 0x529D53, 0xE06D3D,
};

static void refresh_clock(lv_timer_t *timer)
{
    lv_obj_t *label = timer ? (lv_obj_t *)timer->user_data : NULL;
    if (!label) return;
    char text[PANEL_CLOCK_TEXT_SIZE];
    panel_clock_format(time(NULL), text);
    lv_label_set_text(label, text);
}

static void delete_clock_timer(lv_event_t *event)
{
    lv_timer_t *timer = (lv_timer_t *)lv_event_get_user_data(event);
    if (timer) lv_timer_del(timer);
}

static void create_header_clock(lv_obj_t *header)
{
    char text[PANEL_CLOCK_TEXT_SIZE];
    panel_clock_format(time(NULL), text);
    lv_obj_t *clock = panel_widget_label(
        header, text, panel_theme_font_body(), PANEL_COLOR_TEXT);
    lv_obj_set_pos(clock, 399, 19);
    lv_obj_set_width(clock, 65);
    lv_obj_set_style_text_align(clock, LV_TEXT_ALIGN_CENTER, 0);

    lv_timer_t *timer = lv_timer_create(refresh_clock, 1000, clock);
    lv_obj_add_event_cb(clock, delete_clock_timer, LV_EVENT_DELETE, timer);
}

static const char *visual_symbol(panel_feature_visual_t visual)
{
    switch (visual) {
    case PANEL_FEATURE_VISUAL_LIGHT: return LV_SYMBOL_CHARGE;
    case PANEL_FEATURE_VISUAL_GARDEN_VALVE: return LV_SYMBOL_TINT;
    case PANEL_FEATURE_VISUAL_COVER: return LV_SYMBOL_UP;
    case PANEL_FEATURE_VISUAL_SENSOR: return LV_SYMBOL_EYE_OPEN;
    case PANEL_FEATURE_VISUAL_SWITCH:
    default: return LV_SYMBOL_POWER;
    }
}

void panel_dashboard_view_set_health(lv_obj_t *badge,
                                     dashboard_health_t health)
{
    if (!badge) return;
    panel_color_t color = PANEL_COLOR_MUTED;
    if (health == DASHBOARD_HEALTH_LIVE) color = PANEL_COLOR_HEALTHY;
    else if (health == DASHBOARD_HEALTH_PARTIAL) color = PANEL_COLOR_WARNING;
    else if (health == DASHBOARD_HEALTH_ERROR) color = PANEL_COLOR_ERROR;
    // A reconnecting subset is intentionally quiet in the dashboard header.
    // The affected tile carries a compact refresh icon and the management
    // screens retain the exact session state. Reserve this badge for a real
    // panel-wide failure so a transient SSE recovery cannot dominate the UI.
    if (health == DASHBOARD_HEALTH_LIVE ||
        health == DASHBOARD_HEALTH_PARTIAL) {
        lv_obj_add_flag(badge, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_clear_flag(badge, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(badge, health == DASHBOARD_HEALTH_ERROR
                                 ? "ERROR"
                                 : "OFFLINE");
    panel_theme_style_badge(badge, color);
}

void panel_dashboard_view_set_tile_enabled(
    const panel_dashboard_tile_handles_t *handles, bool enabled)
{
    if (!handles || !handles->card) return;
    if (enabled)
        lv_obj_clear_state(handles->card, LV_STATE_DISABLED);
    else
        lv_obj_add_state(handles->card, LV_STATE_DISABLED);
}

void panel_dashboard_view_update_tile(
    const panel_dashboard_tile_handles_t *handles, bool is_on,
    const char *action, uint32_t color, bool exceptional)
{
    if (!handles) return;
    if (handles->state) {
        lv_label_set_text(handles->state, action);
        lv_obj_set_style_text_color(handles->state, lv_color_hex(color), 0);
    }
    if (handles->icon)
        lv_obj_set_style_text_color(handles->icon, lv_color_hex(color), 0);
    if (handles->card) {
        lv_obj_set_style_bg_color(
            handles->card,
            lv_color_hex(is_on ? PANEL_COLOR_ON_SURFACE
                               : PANEL_COLOR_SURFACE), 0);
        lv_obj_set_style_border_color(
            handles->card,
            lv_color_hex(exceptional
                             ? color
                             : (is_on ? PANEL_COLOR_BRAND
                                      : PANEL_COLOR_DIVIDER)), 0);
    }
}

void panel_dashboard_view_set_tile_reconnecting(
    const panel_dashboard_tile_handles_t *handles, bool reconnecting)
{
    if (!handles || !handles->reconnect_icon) return;
    if (reconnecting)
        lv_obj_clear_flag(handles->reconnect_icon, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(handles->reconnect_icon, LV_OBJ_FLAG_HIDDEN);
}

void panel_dashboard_view_update_climate(
    const panel_dashboard_tile_handles_t *handles, bool has_temperature,
    float temperature, bool has_humidity, float humidity,
    const char *fallback, uint32_t color, bool exceptional)
{
    if (!handles) return;
    char temperature_text[20] = {0};
    char humidity_text[20] = {0};
    const bool temperature_ok = has_temperature &&
        panel_environment_format_value(PANEL_ENVIRONMENT_TEMPERATURE,
                                       temperature, temperature_text,
                                       sizeof(temperature_text));
    const bool humidity_ok = has_humidity &&
        panel_environment_format_value(PANEL_ENVIRONMENT_HUMIDITY, humidity,
                                       humidity_text,
                                       sizeof(humidity_text));
    char text[48];
    if (temperature_ok && humidity_ok)
        lv_snprintf(text, sizeof(text), "%s  %s", temperature_text,
                    humidity_text);
    else if (temperature_ok)
        lv_snprintf(text, sizeof(text), "%s", temperature_text);
    else if (humidity_ok)
        lv_snprintf(text, sizeof(text), "%s", humidity_text);
    else
        lv_snprintf(text, sizeof(text), "%s",
                    fallback && fallback[0] ? fallback : "Waiting for data");
    if (handles->state) {
        lv_label_set_text(handles->state, text);
        lv_obj_set_style_text_color(handles->state, lv_color_hex(color), 0);
    }
    if (handles->icon)
        lv_obj_set_style_text_color(handles->icon, lv_color_hex(color), 0);
    if (handles->card) {
        lv_obj_set_style_bg_color(handles->card,
                                  lv_color_hex(PANEL_COLOR_SURFACE), 0);
        lv_obj_set_style_border_color(
            handles->card,
            lv_color_hex(exceptional ? color : PANEL_COLOR_DIVIDER), 0);
    }
}

void panel_dashboard_view_set_environment(
    const panel_dashboard_environment_handles_t *handles,
    const panel_dashboard_environment_t *environment)
{
    if (!handles || !handles->card || !environment) return;
    bool all_valid = true;
    bool any_stale = false;
    for (size_t index = 0; index < ENVIRONMENT_VALUE_COUNT; ++index)
        all_valid = all_valid && environment->valid[index];
    for (size_t index = 0; index < ENVIRONMENT_VALUE_COUNT; ++index)
        any_stale = any_stale || environment->stale[index];
    // Seeed exposes D1L and D1Pro as one target with no verified runtime model
    // identifier. Require the complete D1Pro sensor set so a partial/stray UART
    // frame cannot expose this card on D1L.
    if (!all_valid) {
        lv_obj_add_flag(handles->card, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_clear_flag(handles->card, LV_OBJ_FLAG_HIDDEN);
    if (handles->status) {
        lv_label_set_text(handles->status,
                          any_stale ? "STALE" : "LOCAL");
        lv_obj_set_style_text_color(
            handles->status,
            lv_color_hex(any_stale ? PANEL_COLOR_WARNING
                                   : PANEL_COLOR_HEALTHY), 0);
    }
    for (size_t index = 0; index < ENVIRONMENT_VALUE_COUNT; ++index) {
        if (!handles->values[index]) continue;
        char text[24];
        if (!environment->valid[index] || environment->stale[index] ||
            !panel_environment_format_value(
                (panel_environment_kind_t)index,
                environment->values[index], text, sizeof(text)))
            lv_snprintf(text, sizeof(text), "--");
        lv_label_set_text(handles->values[index], text);
        lv_obj_set_style_text_color(
            handles->values[index],
            lv_color_hex(environment->stale[index]
                             ? PANEL_COLOR_MUTED
                             : s_environment_colors[index]), 0);
    }
}

void panel_dashboard_view_create(
    bool wifi_online, const panel_dashboard_tile_t *tiles, size_t tile_count,
    lv_event_cb_t settings_callback, lv_event_cb_t tile_callback,
    panel_dashboard_tile_handles_t *handles, lv_obj_t **wifi_badge,
    lv_obj_t **health_badge,
    panel_dashboard_environment_handles_t *environment_handles)
{
    const dashboard_layout_t layout = dashboard_layout_for_count(tile_count);
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    lv_obj_t *header = panel_widget_header(
        screen, false, NULL, LV_SYMBOL_WIFI,
        wifi_online ? PANEL_COLOR_HEALTHY : PANEL_COLOR_WARNING,
        true, LV_SYMBOL_LIST, settings_callback, wifi_badge);

    create_header_clock(header);

    if (wifi_badge && *wifi_badge)
        lv_obj_align(*wifi_badge, LV_ALIGN_RIGHT_MID, -88, 0);

    *health_badge = panel_widget_label(header, "LIVE",
                                       panel_theme_font_caption(),
                                       PANEL_COLOR_HEALTHY);
    panel_theme_style_badge(*health_badge, PANEL_COLOR_HEALTHY);
    lv_obj_set_pos(*health_badge, 211, 14);
    lv_obj_set_width(*health_badge, 84);

    for (size_t index = 0; index < tile_count; ++index) {
        const bool is_on = tiles[index].is_on;
        const uint32_t state_color =
            is_on ? PANEL_COLOR_BRAND : PANEL_COLOR_MUTED;
        const uint8_t column = index % layout.columns;
        const uint8_t row = index / layout.columns;
        panel_dashboard_tile_handles_t *tile_handles = &handles[index];

        tile_handles->card = lv_obj_create(screen);
        lv_obj_set_pos(
            tile_handles->card,
            layout.origin_x +
                column * (layout.tile_width + layout.horizontal_gap),
            layout.origin_y +
                row * (layout.tile_height + layout.vertical_gap));
        lv_obj_set_size(tile_handles->card, layout.tile_width,
                        layout.tile_height);
        panel_theme_style_surface(tile_handles->card, false);
        lv_obj_set_style_pad_all(tile_handles->card, 8, 0);
        lv_obj_clear_flag(tile_handles->card, LV_OBJ_FLAG_SCROLLABLE);
        if (tiles[index].interactive) {
            lv_obj_add_flag(tile_handles->card, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_style_bg_color(tile_handles->card,
                                      lv_color_hex(PANEL_COLOR_SURFACE_RAISED),
                                      LV_STATE_PRESSED);
            lv_obj_add_event_cb(tile_handles->card, tile_callback,
                                LV_EVENT_CLICKED,
                                tiles[index].event_user_data);
        } else {
            lv_obj_clear_flag(tile_handles->card, LV_OBJ_FLAG_CLICKABLE);
        }

        tile_handles->icon = panel_widget_icon_plate(
            tile_handles->card, visual_symbol(tiles[index].visual),
            state_color, 0, 0, 26);

        tile_handles->reconnect_icon = panel_widget_label(
            tile_handles->card, LV_SYMBOL_REFRESH,
            panel_theme_font_label(), PANEL_COLOR_WARNING);
        lv_obj_set_pos(tile_handles->reconnect_icon,
                       layout.tile_width - 39, 4);
        lv_obj_add_flag(tile_handles->reconnect_icon, LV_OBJ_FLAG_HIDDEN);

        lv_obj_t *name = panel_widget_label(
            tile_handles->card, tiles[index].name, panel_theme_font_body(),
            PANEL_COLOR_TEXT);
        lv_obj_set_pos(name, 0, 29);
        lv_obj_set_size(name, layout.tile_width - 16, 20);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);

        tile_handles->state = panel_widget_label(
            tile_handles->card,
            tiles[index].interactive
                ? (is_on ? "Turn off" : "Turn on")
                : "Waiting for data",
            &lv_font_montserrat_14, state_color);
        lv_obj_set_pos(tile_handles->state, 0, 51);
        lv_obj_set_size(tile_handles->state, layout.tile_width - 16, 17);
        lv_label_set_long_mode(tile_handles->state, LV_LABEL_LONG_DOT);
        if (tiles[index].interactive)
            panel_dashboard_view_update_tile(tile_handles, is_on,
                                             is_on ? "Turn off" : "Turn on",
                                             state_color, false);
        else
            panel_dashboard_view_update_climate(
                tile_handles, tiles[index].has_temperature,
                tiles[index].temperature, tiles[index].has_humidity,
                tiles[index].humidity, "Waiting for data", PANEL_COLOR_INFO,
                false);
    }

    if (!environment_handles) return;
    environment_handles->card = lv_obj_create(screen);
    lv_obj_set_pos(environment_handles->card, 10, ENVIRONMENT_Y);
    lv_obj_set_size(environment_handles->card, 460, ENVIRONMENT_HEIGHT);
    panel_theme_style_surface(environment_handles->card, false);
    lv_obj_set_style_pad_all(environment_handles->card, 8, 0);
    lv_obj_clear_flag(environment_handles->card, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *heading = panel_widget_label(
        environment_handles->card, "ENVIRONMENT", panel_theme_font_caption(),
        PANEL_COLOR_MUTED);
    lv_obj_set_style_text_letter_space(heading, 2, 0);
    lv_obj_set_pos(heading, 0, 0);
    environment_handles->status = panel_widget_label(
        environment_handles->card, "LOCAL", panel_theme_font_caption(),
        PANEL_COLOR_HEALTHY);
    lv_obj_align(environment_handles->status, LV_ALIGN_TOP_RIGHT, 0, 0);

    for (size_t index = 0; index < ENVIRONMENT_VALUE_COUNT; ++index) {
        const lv_coord_t x = (lv_coord_t)(index * 110);
        lv_obj_t *name = panel_widget_label(
            environment_handles->card, s_environment_names[index],
            &lv_font_montserrat_14, PANEL_COLOR_MUTED);
        lv_obj_set_pos(name, x, 29);
        environment_handles->values[index] = panel_widget_label(
            environment_handles->card, "--", panel_theme_font_body(),
            PANEL_COLOR_TEXT);
        lv_obj_set_pos(environment_handles->values[index], x, 52);
        lv_obj_set_width(environment_handles->values[index], 106);
        lv_label_set_long_mode(environment_handles->values[index],
                               LV_LABEL_LONG_DOT);
    }
    lv_obj_add_flag(environment_handles->card, LV_OBJ_FLAG_HIDDEN);

}
