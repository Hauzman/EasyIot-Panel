#include "panel_dashboard_view.h"

#include <time.h>
#include <string.h>

#include "dashboard_layout.h"
#include "panel_clock.h"
#include "panel_environment_protocol.h"
#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum {
    EMPTY_ADD_BOARD_Y = 92,
    EMPTY_ADD_BOARD_HEIGHT = 54,
    EMPTY_ENVIRONMENT_Y = 160,
    ENVIRONMENT_HEIGHT = 108,
    ENVIRONMENT_VALUE_COUNT = 4,
    ENVIRONMENT_CONTENT_WIDTH = 440,
    TILE_ICON_SIZE = 34,
    TILE_TEXT_X = 49,
    TILE_TRAILING_PAD = 8,
    TILE_ACTIVE_ICON_INK = 0x141A0D,
    HEADER_FIRMWARE_X = 201,
    HEADER_FIRMWARE_WIDTH = 80,
    HEADER_WIFI_X = 288,
    HEADER_WIFI_WIDTH = 44,
    HEADER_WIFI_HEIGHT = 32,
    HEADER_THEME_X = 338,
    HEADER_THEME_WIDTH = 44,
    HEADER_CLOCK_X = 390,
    HEADER_CLOCK_WIDTH = 74,
};

_Static_assert(HEADER_FIRMWARE_X + HEADER_FIRMWARE_WIDTH < HEADER_WIFI_X,
               "firmware and Wi-Fi header zones must not overlap");
_Static_assert(HEADER_WIFI_X + HEADER_WIFI_WIDTH < HEADER_THEME_X,
               "dashboard Wi-Fi and theme header zones must not overlap");
_Static_assert(HEADER_THEME_X + HEADER_THEME_WIDTH < HEADER_CLOCK_X,
               "dashboard theme and clock header zones must not overlap");
_Static_assert(HEADER_CLOCK_X + HEADER_CLOCK_WIDTH <= 480,
               "dashboard clock must fit the display");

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
    lv_obj_set_pos(clock, HEADER_CLOCK_X, 1);
    lv_obj_set_width(clock, HEADER_CLOCK_WIDTH);
    lv_obj_set_style_text_align(clock, LV_TEXT_ALIGN_CENTER, 0);

    lv_timer_t *timer = lv_timer_create(refresh_clock, 1000, clock);
    lv_obj_add_event_cb(clock, delete_clock_timer, LV_EVENT_DELETE, timer);
}

static lv_obj_t *theme_shape(lv_obj_t *parent, lv_coord_t x, lv_coord_t y,
                             lv_coord_t width, lv_coord_t height,
                             lv_coord_t radius, panel_color_t color)
{
    lv_obj_t *shape = lv_obj_create(parent);
    lv_obj_set_pos(shape, x, y);
    lv_obj_set_size(shape, width, height);
    lv_obj_set_style_radius(shape, radius, 0);
    lv_obj_set_style_bg_color(shape, panel_theme_color(color), 0);
    lv_obj_set_style_bg_opa(shape, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(shape, 0, 0);
    lv_obj_set_style_pad_all(shape, 0, 0);
    lv_obj_clear_flag(shape,
                      LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return shape;
}

static lv_obj_t *create_theme_button(lv_obj_t *header,
                                     panel_color_scheme_t color_scheme,
                                     lv_event_cb_t callback)
{
    lv_obj_t *button = lv_btn_create(header);
    lv_obj_set_pos(button, HEADER_THEME_X, 0);
    lv_obj_set_size(button, HEADER_THEME_WIDTH, 46);
    lv_obj_set_style_pad_all(button, 0, 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(button, 0, 0);
    lv_obj_set_style_shadow_width(button, 0, 0);
    lv_obj_set_style_radius(button, 8, 0);
    lv_obj_set_style_bg_color(
        button, panel_theme_color(PANEL_COLOR_SURFACE_RAISED),
        LV_STATE_PRESSED);
    if (callback) lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, NULL);

    if (color_scheme == PANEL_COLOR_SCHEME_DARK) {
        // A compact code-native sun matching the WebUI's "switch to Light"
        // semantics. Keeping it as LVGL primitives avoids an unlicensed asset.
        theme_shape(button, 16, 7, 12, 12, LV_RADIUS_CIRCLE,
                    PANEL_COLOR_BRAND);
        theme_shape(button, 21, -2, 2, 6, 1, PANEL_COLOR_BRAND);
        theme_shape(button, 21, 22, 2, 6, 1, PANEL_COLOR_BRAND);
        theme_shape(button, 7, 12, 6, 2, 1, PANEL_COLOR_BRAND);
        theme_shape(button, 31, 12, 6, 2, 1, PANEL_COLOR_BRAND);
        theme_shape(button, 10, 1, 4, 4, 1, PANEL_COLOR_BRAND);
        theme_shape(button, 30, 1, 4, 4, 1, PANEL_COLOR_BRAND);
        theme_shape(button, 10, 21, 4, 4, 1, PANEL_COLOR_BRAND);
        theme_shape(button, 30, 21, 4, 4, 1, PANEL_COLOR_BRAND);
    } else {
        // A crescent moon indicates the destination theme while Light is active.
        theme_shape(button, 11, 2, 22, 22, LV_RADIUS_CIRCLE,
                    PANEL_COLOR_BRAND);
        theme_shape(button, 20, -2, 20, 20, LV_RADIUS_CIRCLE,
                    PANEL_COLOR_SURFACE);
    }
    return button;
}

static void draw_header_wifi(lv_event_t *event)
{
    lv_obj_t *badge = lv_event_get_target(event);
    lv_draw_ctx_t *draw_ctx = lv_event_get_draw_ctx(event);
    lv_area_t bounds;
    lv_obj_get_coords(badge, &bounds);
    const lv_point_t center = {
        .x = bounds.x1 + HEADER_WIFI_WIDTH / 2,
        .y = bounds.y1 + 24,
    };
    const lv_color_t color = lv_obj_get_style_arc_color(badge, LV_PART_MAIN);

    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init(&arc);
    arc.color = color;
    arc.width = 3;
    arc.rounded = true;
    lv_draw_arc(draw_ctx, &arc, &center, 20, 225, 315);
    lv_draw_arc(draw_ctx, &arc, &center, 14, 225, 315);
    lv_draw_arc(draw_ctx, &arc, &center, 8, 225, 315);

    lv_draw_rect_dsc_t dot;
    lv_draw_rect_dsc_init(&dot);
    dot.bg_color = color;
    dot.radius = LV_RADIUS_CIRCLE;
    const lv_area_t dot_bounds = {
        center.x - 2, center.y - 2, center.x + 2, center.y + 2,
    };
    lv_draw_rect(draw_ctx, &dot, &dot_bounds);
}

void panel_dashboard_view_style_wifi(lv_obj_t *badge, bool online)
{
    if (!badge) return;
    const lv_color_t color = panel_theme_color(
        online ? PANEL_COLOR_HEALTHY : PANEL_COLOR_WARNING);
    if (lv_obj_get_style_arc_color(badge, LV_PART_MAIN).full != color.full)
        lv_obj_set_style_arc_color(badge, color, LV_PART_MAIN);
}

static lv_obj_t *create_header_wifi(lv_obj_t *header, bool online)
{
    lv_obj_t *badge = lv_obj_create(header);
    lv_obj_set_style_bg_opa(badge, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(badge, 0, 0);
    lv_obj_set_style_pad_all(badge, 0, 0);
    lv_obj_set_size(badge, HEADER_WIFI_WIDTH, HEADER_WIFI_HEIGHT);
    lv_obj_set_pos(badge, HEADER_WIFI_X, -7);
    lv_obj_clear_flag(badge, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(badge, draw_header_wifi, LV_EVENT_DRAW_MAIN, NULL);
    panel_dashboard_view_style_wifi(badge, online);
    return badge;
}

static const char *visual_symbol(panel_feature_visual_t visual)
{
    switch (visual) {
    case PANEL_FEATURE_VISUAL_GARDEN_VALVE: return LV_SYMBOL_TINT;
    case PANEL_FEATURE_VISUAL_COVER: return LV_SYMBOL_BARS;
    case PANEL_FEATURE_VISUAL_SENSOR: return LV_SYMBOL_EYE_OPEN;
    case PANEL_FEATURE_VISUAL_SWITCH:
    default: return LV_SYMBOL_POWER;
    }
}

static lv_obj_t *create_feature_icon(lv_obj_t *parent,
                                     panel_feature_visual_t visual,
                                     panel_color_t color, lv_coord_t y)
{
    static const lv_point_t bulb[] = {
        {4, 14}, {4, 11}, {1, 7}, {1, 4}, {4, 1}, {10, 1}, {13, 4},
        {13, 7}, {10, 11}, {10, 14}, {4, 14}, {4, 17}, {10, 17},
        {9, 20}, {5, 20},
    };
    static const lv_point_t thermometer[] = {
        {4, 13}, {4, 3}, {5, 1}, {8, 1}, {9, 3}, {9, 13}, {12, 16},
        {12, 19}, {9, 22}, {4, 22}, {1, 19}, {1, 16}, {4, 13},
    };
    lv_obj_t *plate = theme_shape(parent, 7, y, TILE_ICON_SIZE, TILE_ICON_SIZE,
                                  LV_RADIUS_CIRCLE, PANEL_COLOR_SUNK);
    lv_obj_t *icon;
    if (visual == PANEL_FEATURE_VISUAL_LIGHT ||
        visual == PANEL_FEATURE_VISUAL_CLIMATE_SENSOR) {
        icon = lv_line_create(plate);
        if (visual == PANEL_FEATURE_VISUAL_LIGHT)
            lv_line_set_points(icon, bulb, sizeof(bulb) / sizeof(bulb[0]));
        else
            lv_line_set_points(icon, thermometer,
                               sizeof(thermometer) / sizeof(thermometer[0]));
        lv_obj_set_style_line_width(icon, 2, 0);
        lv_obj_set_style_line_rounded(icon, true, 0);
        lv_obj_set_style_line_color(icon, panel_theme_color(color), 0);
    } else {
        icon = panel_widget_label(plate, visual_symbol(visual),
                                   panel_theme_font_title(), color);
    }
    lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_center(icon);
    return icon;
}

static void set_feature_icon_state(lv_obj_t *icon, bool active, uint32_t color)
{
    if (!icon) return;
    lv_obj_set_style_bg_color(lv_obj_get_parent(icon),
        panel_theme_color(active ? PANEL_COLOR_ON_ACCENT : PANEL_COLOR_SUNK), 0);
    const lv_color_t ink = panel_theme_color(active ? TILE_ACTIVE_ICON_INK : color);
    if (lv_obj_check_type(icon, &lv_line_class))
        lv_obj_set_style_line_color(icon, ink, 0);
    else
        lv_obj_set_style_text_color(icon, ink, 0);
}

void panel_dashboard_view_set_health(lv_obj_t *badge,
                                     dashboard_health_t health,
                                     bool has_hidden_offline)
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
    if (!has_hidden_offline &&
        (health == DASHBOARD_HEALTH_LIVE ||
         health == DASHBOARD_HEALTH_PARTIAL)) {
        lv_obj_add_flag(badge, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_clear_flag(badge, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(badge,
                      health == DASHBOARD_HEALTH_ERROR ? "ERROR" : "OFFLINE");
    if (health != DASHBOARD_HEALTH_ERROR && has_hidden_offline)
        color = PANEL_COLOR_MUTED;
    panel_theme_style_badge(badge, color);
    // The shared badge padding is intentionally generous, but this compact
    // header zone must also fit the seven-character OFFLINE state. Keep the
    // status on one line without changing badges elsewhere in the UI.
    lv_obj_set_style_pad_hor(badge, 4, 0);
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
        lv_obj_set_style_text_color(handles->state, panel_theme_color(color), 0);
    }
    set_feature_icon_state(handles->icon, is_on && !exceptional, color);
    if (handles->card) {
        lv_obj_set_style_bg_color(
            handles->card,
            panel_theme_color(is_on ? PANEL_COLOR_ON_SURFACE
                               : PANEL_COLOR_SURFACE), 0);
        lv_obj_set_style_border_color(
            handles->card,
            panel_theme_color(exceptional
                             ? color
                             : (is_on ? PANEL_COLOR_ON_ACCENT
                                      : PANEL_COLOR_DIVIDER)), 0);
        lv_obj_set_style_border_width(handles->card,
                                      is_on && !exceptional ? 2 : 1, 0);
    }
}

void panel_dashboard_view_set_tile_activity(
    const panel_dashboard_tile_handles_t *handles, bool reconnecting, bool pending)
{
    if (!handles || !handles->activity_label) return;
    lv_obj_t *label = handles->activity_label;
    if (!pending && !reconnecting) {
        lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    const char *text = pending ? "..." : LV_SYMBOL_REFRESH;
    if (strcmp(lv_label_get_text(label), text) != 0) {
        lv_label_set_text_static(label, text);
        lv_obj_set_style_text_color(label, panel_theme_color(
            pending ? PANEL_COLOR_TEXT : PANEL_COLOR_WARNING), 0);
    }
    lv_obj_clear_flag(label, LV_OBJ_FLAG_HIDDEN);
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
        lv_obj_set_style_text_color(handles->state, panel_theme_color(color), 0);
    }
    set_feature_icon_state(handles->icon, false, color);
    if (handles->card) {
        lv_obj_set_style_bg_color(handles->card,
                                  panel_theme_color(PANEL_COLOR_SURFACE), 0);
        lv_obj_set_style_border_color(
            handles->card,
            panel_theme_color(exceptional ? color : PANEL_COLOR_DIVIDER), 0);
    }
}

void panel_dashboard_bind_temperature(panel_dashboard_environment_handles_t *handles,
                                      lv_event_cb_t callback)
{
    if (!handles || !handles->card || !callback) return;
    lv_obj_t *target = lv_obj_create(handles->card);
    lv_obj_remove_style_all(target);
    lv_obj_clear_flag(target, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(target, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(target, 0, 25);
    lv_obj_add_event_cb(target, callback, LV_EVENT_CLICKED, NULL);
    handles->temperature_target = target;
}

void panel_dashboard_view_set_environment(
    const panel_dashboard_environment_handles_t *handles,
    const panel_dashboard_environment_t *environment)
{
    if (!handles || !handles->card || !environment) return;
    const panel_environment_availability_t availability =
        panel_environment_availability(environment->valid,
                                       environment->stale);
    // Seeed exposes D1L and D1Pro as one target with no verified runtime model
    // identifier. A strict, valid RP2040 sensor frame is the only evidence that
    // may expose this card; a no-evidence D1L boot remains hidden.
    if (availability == PANEL_ENVIRONMENT_AVAILABILITY_NONE) {
        lv_obj_add_flag(handles->card, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_clear_flag(handles->card, LV_OBJ_FLAG_HIDDEN);
    if (handles->status) {
        const bool local =
            availability == PANEL_ENVIRONMENT_AVAILABILITY_LOCAL;
        const bool stale =
            availability == PANEL_ENVIRONMENT_AVAILABILITY_STALE;
        lv_label_set_text(handles->status,
                          local ? "LOCAL" : stale ? "STALE" : "PARTIAL");
        lv_obj_set_style_text_color(
            handles->status,
            panel_theme_color(local ? PANEL_COLOR_HEALTHY
                                    : PANEL_COLOR_WARNING), 0);
    }
    size_t visible_count = 0;
    for (size_t index = 0; index < ENVIRONMENT_VALUE_COUNT; ++index)
        if (environment->valid[index]) ++visible_count;
    const lv_coord_t column_width =
        visible_count > 0
            ? (lv_coord_t)(ENVIRONMENT_CONTENT_WIDTH / visible_count)
            : ENVIRONMENT_CONTENT_WIDTH;
    if (handles->temperature_target) {
        lv_obj_set_size(handles->temperature_target, column_width, 53);
        if (environment->valid[PANEL_ENVIRONMENT_TEMPERATURE])
            lv_obj_clear_flag(handles->temperature_target, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(handles->temperature_target, LV_OBJ_FLAG_HIDDEN);
    }
    size_t visible_index = 0;
    for (size_t index = 0; index < ENVIRONMENT_VALUE_COUNT; ++index) {
        if (!handles->names[index] || !handles->values[index]) continue;
        if (!environment->valid[index]) {
            lv_obj_add_flag(handles->names[index], LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(handles->values[index], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        const lv_coord_t x = (lv_coord_t)(visible_index * column_width);
        ++visible_index;
        lv_obj_clear_flag(handles->names[index], LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(handles->values[index], LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(handles->names[index], x, 29);
        lv_obj_set_width(handles->names[index], column_width);
        lv_obj_set_style_text_align(handles->names[index],
                                    LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(handles->values[index], x, 52);
        lv_obj_set_width(handles->values[index], column_width);
        lv_obj_set_style_text_align(handles->values[index],
                                    LV_TEXT_ALIGN_CENTER, 0);
        char text[24];
        if (environment->stale[index] ||
            !panel_environment_format_value(
                (panel_environment_kind_t)index,
                environment->values[index], text, sizeof(text)))
            lv_snprintf(text, sizeof(text), "--");
        lv_label_set_text(handles->values[index], text);
        lv_obj_set_style_text_color(
            handles->values[index],
            panel_theme_color(environment->stale[index]
                             ? PANEL_COLOR_MUTED
                             : s_environment_colors[index]), 0);
    }
}

void panel_dashboard_view_create(
    bool wifi_online, const panel_dashboard_tile_t *tiles, size_t tile_count,
    panel_color_scheme_t color_scheme,
    lv_event_cb_t settings_callback, lv_event_cb_t theme_callback,
    lv_event_cb_t tile_callback, lv_event_cb_t tile_long_press_callback,
    lv_event_cb_t empty_add_board_callback, lv_event_cb_t updates_callback,
    panel_dashboard_tile_handles_t *handles, lv_obj_t **wifi_badge,
    lv_obj_t **health_badge, lv_obj_t **theme_button, lv_obj_t **firmware_label,
    panel_dashboard_environment_handles_t *environment_handles)
{
    const dashboard_layout_t layout = dashboard_layout_for_count(9);
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    lv_obj_t *header = panel_widget_header(
        screen, false, NULL, NULL,
        wifi_online ? PANEL_COLOR_HEALTHY : PANEL_COLOR_WARNING,
        true, LV_SYMBOL_BARS, settings_callback, NULL);

    lv_obj_t *heading = panel_widget_label(
        screen, "Home", &lv_font_montserrat_28, PANEL_COLOR_TEXT);
    lv_obj_set_pos(heading, layout.origin_x + 2, 53);

    create_header_clock(header);
    if (theme_button)
        *theme_button = create_theme_button(header, color_scheme,
                                            theme_callback);

    if (wifi_badge)
        *wifi_badge = create_header_wifi(header, wifi_online);

    if (firmware_label) {
        lv_obj_t *button = lv_obj_create(header);
        lv_obj_set_pos(button, HEADER_FIRMWARE_X, -8);
        lv_obj_set_size(button, HEADER_FIRMWARE_WIDTH, 34);
        lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(button, 0, 0);
        lv_obj_set_style_pad_all(button, 0, 0);
        lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(button, updates_callback, LV_EVENT_CLICKED, NULL);
        *firmware_label = panel_widget_label(
            button, "", panel_theme_font_caption(), PANEL_COLOR_MUTED);
        lv_obj_center(*firmware_label);
    }

    *health_badge = panel_widget_label(screen, "LIVE",
                                       panel_theme_font_caption(),
                                       PANEL_COLOR_HEALTHY);
    panel_theme_style_badge(*health_badge, PANEL_COLOR_HEALTHY);
    lv_obj_set_pos(*health_badge, 366, 56);
    lv_obj_set_width(*health_badge, 100);
    lv_label_set_long_mode(*health_badge, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_pad_hor(*health_badge, 4, 0);
    lv_obj_set_style_text_align(*health_badge, LV_TEXT_ALIGN_CENTER, 0);

    if (empty_add_board_callback) {
        lv_obj_t *button = lv_btn_create(screen);
        lv_obj_set_size(button, 204, EMPTY_ADD_BOARD_HEIGHT);
        lv_obj_align(button, LV_ALIGN_TOP_MID, 0, EMPTY_ADD_BOARD_Y);
        panel_widget_style_primary_button(button);
        lv_obj_add_event_cb(button, empty_add_board_callback,
                            LV_EVENT_CLICKED, NULL);
        lv_obj_t *label = lv_label_create(button);
        lv_label_set_text(label, LV_SYMBOL_PLUS "  Add board");
        lv_obj_set_style_text_font(label, panel_theme_font_body(), 0);
        lv_obj_center(label);
    }

    for (size_t index = 0; index < tile_count; ++index) {
        if (tiles[index].slot == 0 || tiles[index].slot > 9) continue;
        const bool is_on = tiles[index].is_on;
        const uint32_t state_color =
            is_on ? PANEL_COLOR_BRAND : PANEL_COLOR_MUTED;
        const size_t position = tiles[index].slot - 1;
        const uint8_t column = position % layout.columns;
        const uint8_t row = position / layout.columns;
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
        lv_obj_set_style_pad_all(tile_handles->card, 0, 0);
        lv_obj_clear_flag(tile_handles->card, LV_OBJ_FLAG_SCROLLABLE);
        const bool tap_enabled = tile_callback && (tiles[index].interactive ||
                                     tiles[index].visual == PANEL_FEATURE_VISUAL_CLIMATE_SENSOR);
        if (tap_enabled || tile_long_press_callback)
            lv_obj_add_flag(tile_handles->card, LV_OBJ_FLAG_CLICKABLE);
        else
            lv_obj_clear_flag(tile_handles->card, LV_OBJ_FLAG_CLICKABLE);
        if (tap_enabled) {
            lv_obj_set_style_bg_color(tile_handles->card,
                                      panel_theme_color(PANEL_COLOR_SURFACE_RAISED),
                                      LV_STATE_PRESSED);
            lv_obj_add_event_cb(tile_handles->card, tile_callback,
                                LV_EVENT_CLICKED, tiles[index].event_user_data);
        }
        if (tile_long_press_callback)
            lv_obj_add_event_cb(tile_handles->card, tile_long_press_callback,
                                LV_EVENT_LONG_PRESSED,
                                tiles[index].event_user_data);

        tile_handles->icon = create_feature_icon(
            tile_handles->card, tiles[index].visual,
            (panel_color_t)state_color,
            tiles[index].interactive ? (layout.tile_height - TILE_ICON_SIZE) / 2
                                     : 8);

        tile_handles->activity_label = panel_widget_label(
            tile_handles->card, LV_SYMBOL_REFRESH,
            panel_theme_font_label(), PANEL_COLOR_WARNING);
        lv_obj_set_pos(tile_handles->activity_label,
                       layout.tile_width - 23, 3);
        lv_obj_add_flag(tile_handles->activity_label, LV_OBJ_FLAG_HIDDEN);

        lv_obj_t *name = panel_widget_label(
            tile_handles->card, tiles[index].name, panel_theme_font_body(),
            PANEL_COLOR_TEXT);
        lv_obj_set_pos(name, TILE_TEXT_X, tiles[index].interactive ? 20 : 15);
        lv_obj_set_size(name, layout.tile_width - TILE_TEXT_X -
                        TILE_TRAILING_PAD - 4, 20);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);

        tile_handles->state = panel_widget_label(
            tile_handles->card,
            tiles[index].interactive
                ? (is_on ? "On" : "Off")
                : "Waiting for data",
            &lv_font_montserrat_14, state_color);
        const lv_coord_t state_x = tiles[index].interactive ? TILE_TEXT_X : 8;
        lv_obj_set_pos(tile_handles->state, state_x,
                       tiles[index].interactive ? 45 : 53);
        lv_obj_set_size(tile_handles->state,
                        layout.tile_width - state_x - TILE_TRAILING_PAD - 4, 18);
        lv_label_set_long_mode(tile_handles->state, LV_LABEL_LONG_DOT);
        if (tiles[index].interactive)
            panel_dashboard_view_update_tile(tile_handles, is_on,
                                             is_on ? "On" : "Off",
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
    lv_obj_set_pos(environment_handles->card, 10,
                   empty_add_board_callback ? EMPTY_ENVIRONMENT_Y
                                            : PANEL_DASHBOARD_ENVIRONMENT_Y);
    lv_obj_set_size(environment_handles->card, 460, ENVIRONMENT_HEIGHT);
    panel_theme_style_surface(environment_handles->card, false);
    lv_obj_set_style_pad_all(environment_handles->card, 8, 0);
    lv_obj_clear_flag(environment_handles->card, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *environment_title = panel_widget_label(
        environment_handles->card, "ENVIRONMENT", panel_theme_font_caption(),
        PANEL_COLOR_MUTED);
    lv_obj_set_style_text_letter_space(environment_title, 2, 0);
    lv_obj_set_pos(environment_title, 0, 0);
    environment_handles->status = panel_widget_label(
        environment_handles->card, "LOCAL", panel_theme_font_caption(),
        PANEL_COLOR_HEALTHY);
    lv_obj_align(environment_handles->status, LV_ALIGN_TOP_RIGHT, 0, 0);

    for (size_t index = 0; index < ENVIRONMENT_VALUE_COUNT; ++index) {
        const lv_coord_t x = (lv_coord_t)(index * 110);
        environment_handles->names[index] = panel_widget_label(
            environment_handles->card, s_environment_names[index],
            &lv_font_montserrat_14, PANEL_COLOR_MUTED);
        lv_obj_set_pos(environment_handles->names[index], x, 29);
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
