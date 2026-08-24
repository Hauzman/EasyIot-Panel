#include "panel_dashboard_view.h"

#include "dashboard_layout.h"
#include "panel_theme.h"
#include "panel_ui_widgets.h"

void panel_dashboard_view_set_health(lv_obj_t *badge,
                                     dashboard_health_t health)
{
    if (!badge) return;
    panel_color_t color = PANEL_COLOR_MUTED;
    if (health == DASHBOARD_HEALTH_LIVE) color = PANEL_COLOR_HEALTHY;
    else if (health == DASHBOARD_HEALTH_PARTIAL) color = PANEL_COLOR_WARNING;
    else if (health == DASHBOARD_HEALTH_ERROR) color = PANEL_COLOR_ERROR;
    lv_label_set_text(badge, dashboard_health_text(health));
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

void panel_dashboard_view_create(
    bool wifi_online, const panel_dashboard_tile_t *tiles, size_t tile_count,
    lv_event_cb_t settings_callback, lv_event_cb_t tile_callback,
    panel_dashboard_tile_handles_t *handles, lv_obj_t **wifi_badge,
    lv_obj_t **health_badge)
{
    const dashboard_layout_t layout = dashboard_layout_for_count(tile_count);
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, false, NULL, LV_SYMBOL_WIFI,
                        wifi_online ? PANEL_COLOR_HEALTHY
                                    : PANEL_COLOR_WARNING,
                        LV_SYMBOL_SETTINGS, settings_callback, wifi_badge);
    panel_widget_page_heading(screen, "DASHBOARD", NULL);

    *health_badge = panel_widget_label(screen, "LIVE",
                                       panel_theme_font_caption(),
                                       PANEL_COLOR_HEALTHY);
    panel_theme_style_badge(*health_badge, PANEL_COLOR_HEALTHY);
    lv_obj_align(*health_badge, LV_ALIGN_TOP_RIGHT, -16, 65);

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
        lv_obj_set_style_pad_all(tile_handles->card, 10, 0);
        lv_obj_clear_flag(tile_handles->card, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(tile_handles->card, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(tile_handles->card,
                                  lv_color_hex(PANEL_COLOR_SURFACE),
                                  LV_STATE_PRESSED);
        lv_obj_add_event_cb(tile_handles->card, tile_callback,
                            LV_EVENT_CLICKED, tiles[index].event_user_data);

        tile_handles->icon = panel_widget_label(
            tile_handles->card, LV_SYMBOL_POWER, &lv_font_montserrat_20,
            state_color);
        lv_obj_set_pos(tile_handles->icon, 0, 0);

        lv_obj_t *name = panel_widget_label(
            tile_handles->card, tiles[index].name, panel_theme_font_body(),
            PANEL_COLOR_TEXT);
        lv_obj_set_pos(name, 0, 25);
        lv_obj_set_size(name, layout.tile_width - 20, 20);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);

        tile_handles->state = panel_widget_label(
            tile_handles->card, is_on ? "Turn off" : "Turn on",
            &lv_font_montserrat_14, state_color);
        lv_obj_set_pos(tile_handles->state, 0, 50);
        lv_obj_set_size(tile_handles->state, layout.tile_width - 20, 18);
        lv_label_set_long_mode(tile_handles->state, LV_LABEL_LONG_DOT);
        panel_dashboard_view_update_tile(tile_handles, is_on,
                                         is_on ? "Turn off" : "Turn on",
                                         state_color, false);
    }
}
