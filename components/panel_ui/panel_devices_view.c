#include "panel_devices_view.h"

#include <stdint.h>
#include <stdio.h>

#include "panel_device_metadata.h"
#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum {
    PAGE_MARGIN = 16,
    PAGE_WIDTH = 448,
    LIST_BORDER_WIDTH = 1,
    ROW_WIDTH = PAGE_WIDTH - 2 * LIST_BORDER_WIDTH,
    ROW_HEIGHT = 84,
    ROW_TEXT_X = 45,
    ROW_TEXT_GAP = 10,
    ROW_RIGHT_INSET = 10,
    ROW_ACTION_SIZE = 44,
    ROW_ACTION_GAP = 8,
    ROW_ARROW_WIDTH = 24,
    ROW_COUNT_WIDTH = 96,
    SAVED_TEXT_WIDTH = ROW_WIDTH - ROW_TEXT_X - ROW_TEXT_GAP -
                       ROW_RIGHT_INSET - 2 * ROW_ACTION_SIZE - ROW_ACTION_GAP,
    DISCOVERY_TEXT_WIDTH = ROW_WIDTH - ROW_TEXT_X - ROW_TEXT_GAP -
                           ROW_RIGHT_INSET - ROW_ARROW_WIDTH,
};

static lv_obj_t *button(lv_obj_t *screen, lv_coord_t x, lv_coord_t y,
                        lv_coord_t width,
                        const char *text, panel_color_t color,
                        lv_event_cb_t callback)
{
    lv_obj_t *value = lv_btn_create(screen);
    lv_obj_set_pos(value, x, y);
    lv_obj_set_size(value, width, 44);
    panel_theme_style_surface(value, true);
    lv_obj_set_style_radius(value, 12, 0);
    lv_obj_set_style_bg_color(value, panel_theme_color(PANEL_COLOR_SUNK), LV_STATE_PRESSED);
    lv_obj_add_event_cb(value, callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = panel_widget_label(value, text,
                                         panel_theme_font_caption(), color);
    lv_obj_center(label);
    return value;
}

static void add_by_address_row(lv_obj_t *screen, lv_event_cb_t callback)
{
    lv_obj_t *row = lv_btn_create(screen);
    lv_obj_set_pos(row, PAGE_MARGIN, 114);
    lv_obj_set_size(row, PAGE_WIDTH, 56);
    panel_theme_style_surface(row, false);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_bg_color(row, panel_theme_color(PANEL_COLOR_SUNK),
                              LV_STATE_PRESSED);
    lv_obj_add_event_cb(row, callback, LV_EVENT_CLICKED, NULL);

    lv_obj_t *plus = panel_widget_label(
        row, LV_SYMBOL_PLUS, panel_theme_font_caption(), PANEL_COLOR_BRAND);
    lv_obj_set_size(plus, 24, 24);
    lv_obj_set_style_border_width(plus, 1, 0);
    lv_obj_set_style_border_color(plus, panel_theme_color(PANEL_COLOR_BRAND), 0);
    lv_obj_set_style_radius(plus, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_text_align(plus, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_top(plus, 2, 0);
    lv_obj_align(plus, LV_ALIGN_LEFT_MID, 10, 0);

    lv_obj_t *title = panel_widget_label(
        row, "Add by address", panel_theme_font_body(), PANEL_COLOR_TEXT);
    lv_obj_set_pos(title, ROW_TEXT_X, 6);
    lv_obj_t *hint = panel_widget_label(
        row, "Enter IP or hostname", panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(hint, ROW_TEXT_X, 29);
    lv_obj_t *arrow = panel_widget_label(
        row, LV_SYMBOL_RIGHT, panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, -ROW_RIGHT_INSET, 0);
}

static void board_tab(lv_obj_t *screen, lv_coord_t x, const char *text,
                      bool selected, lv_event_cb_t callback)
{
    lv_obj_t *tab = lv_btn_create(screen);
    lv_obj_set_pos(tab, x, 3);
    lv_obj_set_size(tab, (PAGE_WIDTH - 6) / 2, 44);
    if (selected) panel_widget_style_primary_button(tab);
    else {
        panel_theme_style_surface(tab, false);
        lv_obj_set_style_bg_opa(tab, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(tab, 0, 0);
    }
    lv_obj_set_style_radius(tab, LV_RADIUS_CIRCLE, 0);
    lv_obj_clear_flag(tab, LV_OBJ_FLAG_SCROLLABLE);
    if (selected) lv_obj_clear_flag(tab, LV_OBJ_FLAG_CLICKABLE);
    else lv_obj_add_event_cb(tab, callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = panel_widget_label(
        tab, text, panel_theme_font_body(),
        selected ? PANEL_COLOR_BACKGROUND : PANEL_COLOR_TEXT);
    lv_obj_center(label);
}

void panel_devices_view_create(bool show_back, bool wifi_online,
                               panel_devices_tab_t active_tab,
                               bool show_offline_saved,
                               lv_event_cb_t back_callback,
                               lv_event_cb_t saved_tab_callback,
                               lv_event_cb_t add_tab_callback,
                               lv_event_cb_t manual_callback,
                               lv_event_cb_t rescan_callback,
                               lv_event_cb_t offline_filter_callback,
                               panel_devices_view_handles_t *handles)
{
    lv_obj_t *screen = lv_scr_act();
    handles->active_tab = active_tab;
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, show_back, back_callback,
                        wifi_online ? "ONLINE" : "OFFLINE",
                        wifi_online ? PANEL_COLOR_HEALTHY
                                    : PANEL_COLOR_WARNING,
                        false, NULL, NULL, &handles->header_status);
    const bool discover = active_tab == PANEL_DEVICES_TAB_DISCOVER;
    lv_obj_t *tabs = lv_obj_create(screen);
    lv_obj_set_pos(tabs, PAGE_MARGIN, 56);
    lv_obj_set_size(tabs, PAGE_WIDTH, 50);
    panel_theme_style_surface(tabs, true);
    lv_obj_set_style_radius(tabs, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(tabs, 0, 0);
    lv_obj_set_style_pad_all(tabs, 0, 0);
    lv_obj_clear_flag(tabs, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    board_tab(tabs, 3, LV_SYMBOL_LIST "  My boards", !discover, saved_tab_callback);
    board_tab(tabs, PAGE_WIDTH / 2, LV_SYMBOL_PLUS "  Add board", discover, add_tab_callback);
    if (discover) {
        add_by_address_row(screen, manual_callback);
        button(screen, PAGE_MARGIN + PAGE_WIDTH - 108, 174, 108,
               LV_SYMBOL_REFRESH "  Rescan", PANEL_COLOR_BRAND, rescan_callback);
    } else {
        button(screen, PAGE_MARGIN, 114, PAGE_WIDTH,
               show_offline_saved ? LV_SYMBOL_EYE_CLOSE "  Hide offline boards"
                                  : LV_SYMBOL_EYE_OPEN "  Show offline boards",
               show_offline_saved ? PANEL_COLOR_INFO : PANEL_COLOR_MUTED,
               offline_filter_callback);
    }

    handles->status = panel_widget_label(
        screen, discover ? "Searching for EasyIot devices"
                         : "Saved boards",
        &lv_font_montserrat_14,
        PANEL_COLOR_INFO);
    lv_obj_set_pos(handles->status, PAGE_MARGIN + 2, discover ? 187 : 168);
    lv_obj_set_width(handles->status, discover ? PAGE_WIDTH - 120 : PAGE_WIDTH);

    handles->list = lv_obj_create(screen);
    const lv_coord_t list_y = discover ? 222 : 192;
    lv_obj_set_pos(handles->list, PAGE_MARGIN, list_y);
    lv_obj_set_size(handles->list, PAGE_WIDTH, 480 - PAGE_MARGIN - list_y);
    lv_obj_set_flex_flow(handles->list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(handles->list, 0, 0);
    lv_obj_set_style_pad_row(handles->list, discover ? 3 : 1, 0);
    lv_obj_set_style_bg_color(handles->list,
                              panel_theme_color(PANEL_COLOR_SURFACE), 0);
    lv_obj_set_style_bg_opa(handles->list, discover ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(handles->list, discover ? 0 : LIST_BORDER_WIDTH, 0);
    lv_obj_set_style_border_color(handles->list,
                                  panel_theme_color(PANEL_COLOR_DIVIDER), 0);
    lv_obj_set_style_radius(handles->list, 14, 0);
    lv_obj_set_scrollbar_mode(handles->list, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_style_bg_color(handles->list,
                              panel_theme_color(PANEL_COLOR_MUTED),
                              LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(handles->list, LV_OPA_50,
                            LV_PART_SCROLLBAR);
}

static void row_action(lv_obj_t *row, lv_coord_t right_inset,
                       const char *symbol, panel_color_t color,
                       lv_event_cb_t callback, size_t source_index)
{
    lv_obj_t *action = lv_btn_create(row);
    lv_obj_set_size(action, ROW_ACTION_SIZE, ROW_ACTION_SIZE);
    lv_obj_align(action, LV_ALIGN_RIGHT_MID, -right_inset, 0);
    panel_theme_style_surface(action, true);
    lv_obj_set_style_radius(action, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(action, panel_theme_color(PANEL_COLOR_SUNK), 0);
    lv_obj_set_style_bg_color(action, panel_theme_color(PANEL_COLOR_HOVER),
                              LV_STATE_PRESSED);
    lv_obj_clear_flag(action, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_add_event_cb(action, callback, LV_EVENT_CLICKED,
                        (void *)(uintptr_t)source_index);
    lv_obj_t *icon = panel_widget_label(
        action, symbol, panel_theme_font_body(), color);
    lv_obj_center(icon);
}

void panel_devices_view_render(
    const panel_devices_view_handles_t *handles,
    const panel_devices_view_item_t *items, size_t item_count,
    const char *empty_text,
    lv_event_cb_t row_callback, lv_event_cb_t dashboard_remove_callback,
    lv_event_cb_t saved_remove_callback,
    lv_obj_t **row_status_handles)
{
    if (!handles || !handles->list) return;
    const lv_coord_t scroll_y = lv_obj_get_scroll_y(handles->list);
    lv_obj_clean(handles->list);
    for (size_t index = 0; index < item_count; ++index) {
        const panel_devices_view_item_t *item = &items[index];
        const easyiot_discovered_device_t *device = item->device;
        const bool on_dashboard = item->dashboard_control_count > 0;
        const bool saved_view =
            handles->active_tab == PANEL_DEVICES_TAB_DASHBOARD;
        const lv_coord_t text_width =
            saved_view ? SAVED_TEXT_WIDTH : DISCOVERY_TEXT_WIDTH;
        const bool show_status = saved_view || item->session_known;
        const lv_coord_t height = show_status ? ROW_HEIGHT : 58;
        lv_obj_t *row = lv_obj_create(handles->list);
        lv_obj_set_size(row, LV_PCT(100), height);
        lv_obj_set_flex_grow(row, 0);
        lv_obj_set_style_radius(row, saved_view ? 0 : 10, 0);
        lv_obj_set_style_pad_all(row, 0, 0);
        lv_obj_set_style_bg_color(row,
                                  panel_theme_color(PANEL_COLOR_SURFACE_RAISED), 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        if (row_callback) {
            lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_style_bg_color(row, panel_theme_color(PANEL_COLOR_SURFACE),
                                      LV_STATE_PRESSED);
            lv_obj_add_event_cb(row, row_callback, LV_EVENT_CLICKED,
                                (void *)(uintptr_t)item->source_index);
        }

        panel_widget_board_icon(row);
        lv_obj_t *name = panel_widget_label(
            row, device->instance, panel_theme_font_body(), PANEL_COLOR_TEXT);
        lv_obj_set_pos(name, ROW_TEXT_X, show_status ? 7 : 8);
        lv_obj_set_size(name, text_width, 20);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);

        if (show_status) {
            const char *status = "SAVED";
            panel_color_t status_color =
                item->discovered ? PANEL_COLOR_INFO : PANEL_COLOR_WARNING;
            if (item->session_known) {
                status = item->session_status.text;
                switch (item->session_status.role) {
                case PANEL_STATUS_HEALTHY: status_color = PANEL_COLOR_HEALTHY; break;
                case PANEL_STATUS_WARNING: status_color = PANEL_COLOR_WARNING; break;
                case PANEL_STATUS_ERROR: status_color = PANEL_COLOR_ERROR; break;
                default: status_color = PANEL_COLOR_MUTED; break;
                }
            }
            lv_obj_t *badge = panel_widget_label(
                row, status, panel_theme_font_caption(), status_color);
            row_status_handles[item->source_index] = badge;
            panel_theme_style_badge(badge, status_color);
            lv_obj_set_pos(badge, ROW_TEXT_X, 52);
            lv_obj_set_width(badge, LV_SIZE_CONTENT);
            lv_obj_set_style_max_width(
                badge, saved_view ? text_width - ROW_COUNT_WIDTH - ROW_TEXT_GAP
                                  : text_width, 0);
            lv_label_set_long_mode(badge, LV_LABEL_LONG_DOT);
        } else {
            row_status_handles[item->source_index] = NULL;
        }

        if (saved_view) {
            char selected[24];
            snprintf(selected, sizeof(selected), "%u control%s",
                     (unsigned)item->dashboard_control_count,
                     item->dashboard_control_count == 1 ? "" : "s");
            lv_obj_t *count = panel_widget_label(
                row, selected, panel_theme_font_caption(), PANEL_COLOR_MUTED);
            lv_obj_set_pos(count, ROW_TEXT_X + text_width - ROW_COUNT_WIDTH, 56);
            lv_obj_set_width(count, ROW_COUNT_WIDTH);
            lv_obj_set_style_text_align(count, LV_TEXT_ALIGN_RIGHT, 0);
            lv_label_set_long_mode(count, LV_LABEL_LONG_DOT);
        }

        char endpoint[152];
        const char *host = device->ipv4[0] ? device->ipv4 : device->hostname;
        if (!panel_device_metadata_format(
                host, device->port, device->firmware, item->discovered,
                endpoint, sizeof(endpoint)))
            snprintf(endpoint, sizeof(endpoint), "Endpoint unavailable");
        lv_obj_t *metadata = panel_widget_label(
            row, endpoint, panel_theme_font_caption(), PANEL_COLOR_MUTED);
        lv_obj_set_pos(metadata, ROW_TEXT_X, show_status ? 32 : 30);
        lv_obj_set_size(metadata, text_width, 18);
        lv_label_set_long_mode(metadata, LV_LABEL_LONG_DOT);
        if (on_dashboard && dashboard_remove_callback) {
            row_action(row,
                       ROW_RIGHT_INSET + ROW_ACTION_SIZE + ROW_ACTION_GAP,
                       LV_SYMBOL_EYE_CLOSE, PANEL_COLOR_WARNING,
                       dashboard_remove_callback, item->source_index);
        }
        if (saved_remove_callback) {
            row_action(row, ROW_RIGHT_INSET, LV_SYMBOL_TRASH,
                       PANEL_COLOR_ERROR, saved_remove_callback,
                       item->source_index);
        } else if (!saved_view && row_callback) {
            lv_obj_t *arrow = panel_widget_label(
                row, LV_SYMBOL_RIGHT, &lv_font_montserrat_20,
                PANEL_COLOR_BRAND);
            lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, -ROW_RIGHT_INSET, 0);
        }
    }
    if (item_count == 0) {
        lv_obj_t *empty = panel_widget_label(
            handles->list, empty_text,
            panel_theme_font_body(), PANEL_COLOR_MUTED);
        lv_obj_add_flag(empty, LV_OBJ_FLAG_IGNORE_LAYOUT);
        lv_obj_set_width(empty, PAGE_WIDTH - 40);
        lv_obj_set_style_text_align(empty, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(empty);
    }
    if (scroll_y > 0) {
        lv_obj_update_layout(handles->list);
        lv_obj_scroll_to_y(handles->list, scroll_y, LV_ANIM_OFF);
    }
}
