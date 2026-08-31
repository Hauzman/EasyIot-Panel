#include "panel_devices_view.h"

#include <stdint.h>
#include <stdio.h>

#include "panel_device_metadata.h"
#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum { PAGE_MARGIN = 16, PAGE_WIDTH = 448 };

static lv_obj_t *button(lv_obj_t *screen, lv_coord_t x, lv_coord_t y,
                        lv_coord_t width,
                        const char *text, panel_color_t color,
                        lv_event_cb_t callback)
{
    lv_obj_t *value = lv_btn_create(screen);
    lv_obj_set_pos(value, x, y);
    lv_obj_set_size(value, width, 42);
    panel_widget_style_button(value, color);
    lv_obj_add_event_cb(value, callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = panel_widget_label(value, text,
                                         panel_theme_font_caption(), color);
    lv_obj_center(label);
    return value;
}

void panel_devices_view_create(bool show_back, bool wifi_online,
                               panel_devices_tab_t active_tab,
                               bool show_offline_saved,
                               lv_event_cb_t back_callback,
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
    panel_widget_page_heading(
        screen,
        discover ? LV_SYMBOL_PLUS "  ADD BOARD"
                 : LV_SYMBOL_DIRECTORY "  MY BOARDS",
        discover ? "New boards on this Wi-Fi network"
                 : "Saved boards and their selected controls");
    if (discover) {
        button(screen, PAGE_MARGIN, 108, 286, LV_SYMBOL_REFRESH "  RESCAN",
               PANEL_COLOR_BRAND, rescan_callback);
        button(screen, 310, 108, 154, "MANUAL", PANEL_COLOR_MUTED,
               manual_callback);
    } else {
        button(screen, PAGE_MARGIN, 108, PAGE_WIDTH,
               show_offline_saved ? LV_SYMBOL_EYE_CLOSE "  HIDE OFFLINE SAVED"
                                  : LV_SYMBOL_EYE_OPEN "  SHOW OFFLINE SAVED",
               show_offline_saved ? PANEL_COLOR_INFO : PANEL_COLOR_MUTED,
               offline_filter_callback);
    }

    handles->status = panel_widget_label(
        screen, discover ? "Searching for EasyIot devices"
                         : "Saved boards",
        &lv_font_montserrat_14,
        PANEL_COLOR_INFO);
    lv_obj_set_pos(handles->status, PAGE_MARGIN, 157);
    lv_obj_set_width(handles->status, PAGE_WIDTH);

    handles->list = lv_obj_create(screen);
    lv_obj_set_pos(handles->list, PAGE_MARGIN, 180);
    lv_obj_set_size(handles->list, PAGE_WIDTH, 284);
    lv_obj_set_flex_flow(handles->list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(handles->list, 0, 0);
    lv_obj_set_style_pad_row(handles->list, 1, 0);
    lv_obj_set_style_bg_color(handles->list,
                              panel_theme_color(PANEL_COLOR_DIVIDER), 0);
    lv_obj_set_style_border_width(handles->list, 1, 0);
    lv_obj_set_style_border_color(handles->list,
                                  panel_theme_color(PANEL_COLOR_DIVIDER), 0);
    lv_obj_set_style_radius(handles->list, 8, 0);
    lv_obj_set_scrollbar_mode(handles->list, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_style_bg_color(handles->list,
                              panel_theme_color(PANEL_COLOR_MUTED),
                              LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(handles->list, LV_OPA_50,
                            LV_PART_SCROLLBAR);

    lv_obj_t *empty = panel_widget_label(
        handles->list, "Searching local network...",
        panel_theme_font_body(), PANEL_COLOR_MUTED);
    lv_obj_set_width(empty, PAGE_WIDTH - 32);
    lv_obj_set_style_text_align(empty, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(empty, LV_ALIGN_TOP_MID, 0, 28);
}

void panel_devices_view_render(
    const panel_devices_view_handles_t *handles,
    const panel_devices_view_item_t *items, size_t item_count,
    lv_event_cb_t row_callback, lv_event_cb_t dashboard_remove_callback,
    lv_event_cb_t saved_remove_callback,
    lv_obj_t **row_status_handles)
{
    if (!handles || !handles->list) return;
    lv_obj_clean(handles->list);
    for (size_t index = 0; index < item_count; ++index) {
        const panel_devices_view_item_t *item = &items[index];
        const easyiot_discovered_device_t *device = item->device;
        const bool on_dashboard = item->dashboard_control_count > 0;
        const bool has_saved_remove = saved_remove_callback != NULL;
        lv_obj_t *row = lv_obj_create(handles->list);
        lv_obj_set_size(row, LV_PCT(100), 76);
        lv_obj_set_flex_grow(row, 0);
        lv_obj_set_style_radius(row, 0, 0);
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

        panel_widget_icon_plate(
            row, LV_SYMBOL_HOME,
            on_dashboard ? PANEL_COLOR_HEALTHY : PANEL_COLOR_BRAND,
            8, 19, 34);
        lv_obj_t *name = panel_widget_label(
            row, device->instance, panel_theme_font_body(), PANEL_COLOR_TEXT);
        lv_obj_set_pos(name, 52, 9);
        lv_obj_set_width(name, has_saved_remove ? 190 : 204);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);

        char status[48];
        panel_color_t status_color = PANEL_COLOR_MUTED;
        if (item->session_known) {
            snprintf(status, sizeof(status), "%s", item->session_status.text);
            status_color = (panel_color_t)(
                item->session_status.role == PANEL_STATUS_HEALTHY
                    ? PANEL_COLOR_HEALTHY
                : item->session_status.role == PANEL_STATUS_WARNING
                    ? PANEL_COLOR_WARNING
                : item->session_status.role == PANEL_STATUS_ERROR
                    ? PANEL_COLOR_ERROR
                    : PANEL_COLOR_MUTED);
        } else if (item->discovered) {
            snprintf(status, sizeof(status), "%s",
                     item->saved ? "SAVED" : "DISCOVERED");
            status_color = item->saved ? PANEL_COLOR_INFO : PANEL_COLOR_MUTED;
        } else {
            snprintf(status, sizeof(status), "SAVED");
            status_color = PANEL_COLOR_WARNING;
        }
        row_status_handles[item->source_index] = panel_widget_label(
            row, status, panel_theme_font_caption(), status_color);
        panel_theme_style_badge(row_status_handles[item->source_index],
                                status_color);
        lv_obj_set_pos(row_status_handles[item->source_index],
                       has_saved_remove ? 250 : 270, 11);
        lv_obj_set_width(row_status_handles[item->source_index],
                         has_saved_remove ? 98 : 124);
        lv_obj_set_style_text_align(row_status_handles[item->source_index],
                                    LV_TEXT_ALIGN_RIGHT, 0);
        lv_label_set_long_mode(row_status_handles[item->source_index],
                               LV_LABEL_LONG_DOT);

        char endpoint[152];
        const char *host = device->ipv4[0] ? device->ipv4 : device->hostname;
        if (!panel_device_metadata_format(
                host, device->port, device->firmware, item->discovered,
                endpoint, sizeof(endpoint)))
            snprintf(endpoint, sizeof(endpoint), "Endpoint unavailable");
        lv_obj_t *metadata = panel_widget_label(
            row, endpoint, panel_theme_font_caption(), PANEL_COLOR_MUTED);
        lv_obj_set_pos(metadata, 52, 40);
        lv_obj_set_width(metadata, has_saved_remove ? 296 : 338);
        lv_label_set_long_mode(metadata, LV_LABEL_LONG_DOT);
        if (on_dashboard && dashboard_remove_callback) {
            lv_obj_t *remove = lv_btn_create(row);
            lv_obj_set_size(remove, 42, 42);
            lv_obj_align(remove, LV_ALIGN_RIGHT_MID,
                         saved_remove_callback ? -50 : -4, 0);
            panel_widget_style_button(remove, PANEL_COLOR_WARNING);
            lv_obj_clear_flag(remove, LV_OBJ_FLAG_EVENT_BUBBLE);
            lv_obj_add_event_cb(remove, dashboard_remove_callback,
                                LV_EVENT_CLICKED,
                                (void *)(uintptr_t)item->source_index);
            lv_obj_t *label = panel_widget_label(
                remove, LV_SYMBOL_EYE_CLOSE, panel_theme_font_body(),
                PANEL_COLOR_WARNING);
            lv_obj_center(label);
        }
        if (saved_remove_callback) {
            lv_obj_t *remove = lv_btn_create(row);
            lv_obj_set_size(remove, 42, 42);
            lv_obj_align(remove, LV_ALIGN_RIGHT_MID, -4, 0);
            panel_widget_style_button(remove, PANEL_COLOR_ERROR);
            lv_obj_clear_flag(remove, LV_OBJ_FLAG_EVENT_BUBBLE);
            lv_obj_add_event_cb(remove, saved_remove_callback,
                                LV_EVENT_CLICKED,
                                (void *)(uintptr_t)item->source_index);
            lv_obj_t *label = panel_widget_label(
                remove, LV_SYMBOL_TRASH, panel_theme_font_body(),
                PANEL_COLOR_ERROR);
            lv_obj_center(label);
        } else if (!dashboard_remove_callback && row_callback) {
            lv_obj_t *arrow = panel_widget_label(
                row, ">", &lv_font_montserrat_20, PANEL_COLOR_BRAND);
            lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, -10, 0);
        }
    }
    if (item_count == 0) {
        lv_obj_t *empty = panel_widget_label(
            handles->list,
            handles->active_tab == PANEL_DEVICES_TAB_DISCOVER
                ? "No new boards found"
                : "No saved boards",
            panel_theme_font_body(), PANEL_COLOR_MUTED);
        lv_obj_set_width(empty, PAGE_WIDTH - 32);
        lv_obj_set_style_text_align(empty, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(empty, LV_ALIGN_TOP_MID, 0, 28);
    }
}
